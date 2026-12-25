-- =====================================================================
--  Sieć wypożyczalni sprzętu zimowego – baza na serwerze (Supabase / PostgreSQL)
--
--  Serwer to wspólny stan całej sieci. Każdy oddział pracuje lokalnie
--  na plikach i wysyła tu swoje operacje, gdy ma internet.
--
--  Uruchomienie: Supabase -> SQL Editor -> wkleić cały plik -> Run.
-- =====================================================================


-- ---------------------------------------------------------------------
-- Oddziały
-- ---------------------------------------------------------------------
create table oddzialy (
    id          text primary key,                 -- np. 'ZAKOPANE'
    nazwa       text not null,
    adres       text,
    utworzono   timestamptz not null default now()
);


-- ---------------------------------------------------------------------
-- Sprzęt – jedna sztuka = jedna naklejka NFC
-- ---------------------------------------------------------------------
create table sprzet (
    uid                  text primary key,        -- UID naklejki w HEX, np. '04A1B2C3'
    typ                  text not null
                         check (typ in ('narty', 'snowboard', 'buty', 'kask', 'kijki')),
    nazwa                text not null,
    cechy                jsonb not null default '{}',  -- {"dlugosc":170,"din":8} / {"rozmiar":42}
    oddzial_macierzysty  text not null references oddzialy(id),
    lokalizacja          text not null references oddzialy(id),
    stan                 text not null default 'dostepny'
                         check (stan in ('dostepny', 'wypozyczony', 'w_transporcie',
                                         'w_serwisie', 'uszkodzony', 'zgubiony')),
    zmieniono            timestamptz not null default now(),

    check (uid ~ '^[0-9A-F]{8,20}$')               -- 4–10 bajtów, wielkie litery
);

create index sprzet_lokalizacja_stan on sprzet (lokalizacja, stan);
create index sprzet_typ on sprzet (typ);


-- ---------------------------------------------------------------------
-- Konta klientów strony WWW. Hasło tylko jako skrót (PBKDF2), nigdy wprost.
-- Usunięcie konta usuwa też jego rezerwacje; wypożyczenia zostają do rozliczeń, bez powiązania z kontem.
-- ---------------------------------------------------------------------
create table konta (
    id            uuid primary key default gen_random_uuid(),
    email         text not null unique check (email = lower(email)),
    haslo         text not null,                  -- 'powtórzenia$sól$skrót'
    imie          text not null,
    nazwisko      text not null,
    telefon       text not null,
    potwierdzone  boolean not null default false, -- adres potwierdzony linkiem z wiadomości
    regulamin     text not null,                  -- wersja przyjęta przy zakładaniu konta
    utworzono     timestamptz not null default now(),
    logowanie     timestamptz not null default now()    -- ostatnie
);


-- ---------------------------------------------------------------------
-- Klucze dostępu (passkey) do kont: logowanie odciskiem palca, twarzą albo PIN-em urządzenia.
-- ---------------------------------------------------------------------
create table klucze_dostepu (
    id         text primary key,                  -- numer klucza nadany przez urządzenie klienta
    konto      uuid not null references konta(id) on delete cascade,
    klucz      text not null,                     -- publiczny; zalogować się nim nie da
    licznik    bigint not null default 0,         -- ile razy podpisał; 0 = urządzenie nie liczy
    nazwa      text not null,
    utworzono  timestamptz not null default now(),
    uzyto      timestamptz                        -- ostatnie logowanie
);
create index klucze_dostepu_konto on klucze_dostepu (konto);


-- ---------------------------------------------------------------------
-- Rezerwacje ze strony WWW i przez telefon: rodzaj i rozmiar, a konkretną sztukę wydaje oddział.
-- ---------------------------------------------------------------------
create sequence numery_rezerwacji start 100001;

create table rezerwacje (
    id            text primary key default 'R-' || nextval('numery_rezerwacji'),
    konto         uuid references konta(id) on delete cascade,   -- puste: klient zadzwonił, rezerwację wpisał oddział
    klient_imie       text,                       -- dane klienta bez konta
    klient_nazwisko   text,
    klient_telefon    text,
    oddzial       text not null references oddzialy(id),
    data_od       date not null,                  -- dzień odbioru
    godzina       time,                           -- o której klient chce przyjść; puste = nie wie
    data_do       date not null,                  -- dzień zwrotu
    pozycje       jsonb not null check (jsonb_typeof(pozycje) = 'array' and pozycje <> '[]'),
                                                  -- [{"rodzaj":"narty","rozmiar":"170"}]
    taryfa        text not null,                  -- jak w aplikacji: dzienna, weekendowa, tygodniowa
    cena          numeric(10,2) not null,
    kaucja        numeric(10,2) not null,
    status        text not null default 'nowa'
                  check (status in ('nowa', 'odebrana', 'anulowana', 'nieodebrana')),
    utworzono     timestamptz not null default now(),
    zmieniono     timestamptz not null default now(),

    check (data_do > data_od),
    check (konto is not null or klient_nazwisko is not null)
);

create index rezerwacje_konto on rezerwacje (konto);
create index rezerwacje_oddzial_status on rezerwacje (oddzial, status);


-- ---------------------------------------------------------------------
-- Wypożyczenia – potrzebne na serwerze, żeby zwrot mógł przyjąć inny oddział.
-- Dane klienta tylko w zakresie potrzebnym do rozliczenia zwrotu.
-- ---------------------------------------------------------------------
create table wypozyczenia (
    id                text primary key,           -- ID nadawane przez aplikację, np. 'ZAKOPANE-000123'
    oddzial           text not null references oddzialy(id),
    klient_imie       text not null,
    klient_nazwisko   text not null,
    klient_telefon    text not null,
    data_od           timestamptz not null,
    data_do           timestamptz not null,       -- planowany termin zwrotu
    kaucja            numeric(10,2) not null default 0,
    status            text not null default 'otwarte'
                      check (status in ('otwarte', 'zamkniete')),
    zmieniono         timestamptz not null default now(),
    konto             uuid references konta(id) on delete set null,      -- konto klienta na stronie WWW
    rezerwacja        text references rezerwacje(id) on delete set null, -- z której rezerwacji

    check (data_do > data_od)
);

create index wypozyczenia_status on wypozyczenia (status);
create index wypozyczenia_konto on wypozyczenia (konto);


-- Pozycje wypożyczenia – sztuki sprzętu w jednym wypożyczeniu
create table pozycje_wypozyczenia (
    wypozyczenie_id   text not null references wypozyczenia(id) on delete cascade,
    uid               text not null references sprzet(uid),
    cena              numeric(10,2) not null,
    data_zwrotu       timestamptz,                -- null = jeszcze nie zwrócone
    oddzial_zwrotu    text references oddzialy(id),
    kara              numeric(10,2) not null default 0,

    primary key (wypozyczenie_id, uid)
);

-- Jedna sztuka może być naraz tylko w jednym niezwróconym wypożyczeniu
create unique index pozycje_niezwrocone on pozycje_wypozyczenia (uid) where data_zwrotu is null;


-- ---------------------------------------------------------------------
-- Zamówienia sprzętu z innego oddziału (tylko online)
-- ---------------------------------------------------------------------
create table zamowienia (
    id            text primary key,               -- np. 'SZCZYRK-Z-000007'
    uid           text not null references sprzet(uid),
    z_oddzialu    text not null references oddzialy(id),
    do_oddzialu   text not null references oddzialy(id),
    status        text not null default 'nowe'
                  check (status in ('nowe', 'wyslane', 'dostarczone', 'anulowane')),
    doplata       numeric(10,2) not null default 0,
    utworzono     timestamptz not null default now(),
    zmieniono     timestamptz not null default now(),

    check (z_oddzialu <> do_oddzialu)
);


-- ---------------------------------------------------------------------
-- Log operacji – wszystko, co oddziały wysłały z kolejki synchronizacji.
-- id_operacji nadaje aplikacja: ponowne wysłanie tej samej operacji
-- (np. po zerwaniu połączenia) nie tworzy duplikatu.
-- ---------------------------------------------------------------------
create table operacje (
    id_operacji   text primary key,               -- np. 'ZAKOPANE-OP-000456'
    oddzial       text not null references oddzialy(id),
    typ           text not null
                  check (typ in ('wypozyczenie', 'zwrot', 'przedluzenie', 'nowy_sprzet',
                                 'zmiana_stanu', 'zamowienie', 'wyslanie', 'dostawa')),
    uid           text references sprzet(uid),
    czas          timestamptz not null,           -- czas operacji w oddziale (nie czas wysłania)
    dane          jsonb not null default '{}',
    odebrano      timestamptz not null default now()
);

create index operacje_czas on operacje (czas);


-- ---------------------------------------------------------------------
-- Automatyczne ustawianie kolumny "zmieniono" przy każdej zmianie
-- ---------------------------------------------------------------------
create function ustaw_zmieniono() returns trigger
language plpgsql
set search_path = ''
as $$
begin
    new.zmieniono = now();
    return new;
end;
$$;

create trigger sprzet_zmieniono       before update on sprzet       for each row execute function ustaw_zmieniono();
create trigger wypozyczenia_zmieniono before update on wypozyczenia for each row execute function ustaw_zmieniono();
create trigger zamowienia_zmieniono   before update on zamowienia   for each row execute function ustaw_zmieniono();
create trigger rezerwacje_zmieniono   before update on rezerwacje   for each row execute function ustaw_zmieniono();


-- ---------------------------------------------------------------------
-- Wypożyczenie z rezerwacji: rezerwacja staje się odebrana. Konto albo rezerwacja usunięte,
-- zanim oddział wysłał wypożyczenie, nie mogą zatrzymać jego kolejki synchronizacji.
-- ---------------------------------------------------------------------
create function polacz_z_rezerwacja() returns trigger
language plpgsql security definer
set search_path = ''
as $$
begin
    update public.rezerwacje set status = 'odebrana' where id = new.rezerwacja and status <> 'odebrana';
    new.konto = (select id from public.konta where id = new.konto);
    new.rezerwacja = (select id from public.rezerwacje where id = new.rezerwacja);
    return new;
end;
$$;

create trigger wypozyczenia_rezerwacja before insert on wypozyczenia for each row
    when (new.konto is not null or new.rezerwacja is not null)
    execute function polacz_z_rezerwacja();


-- ---------------------------------------------------------------------
-- Porządki: dane nie leżą dłużej, niż mówi polityka prywatności strony.
-- Raz dziennie woła je serwer strony WWW.
-- ---------------------------------------------------------------------
create function porzadki() returns void
language sql
set search_path = ''
as $$
    update public.rezerwacje set status = 'nieodebrana'
        where status = 'nowa' and data_od < (now() at time zone 'Europe/Warsaw')::date;
    delete from public.rezerwacje where data_do < current_date - interval '1 year';
    delete from public.konta where not potwierdzone and utworzono < now() - interval '7 days';
    delete from public.konta where logowanie < now() - interval '3 years';
    -- Log ma kopie danych klientów, a do synchronizacji potrzebne są tylko świeże operacje
    delete from public.operacje where czas < now() - interval '1 year';
    -- Rozliczenia podatkowe: 6 lat od końca roku wypożyczenia
    update public.wypozyczenia w set klient_imie = 'usunięto', klient_nazwisko = 'usunięto', klient_telefon = ''
        where status = 'zamkniete' and klient_nazwisko <> 'usunięto' and data_do < date_trunc('year', now()) - interval '6 years'
          and not exists (select 1 from public.pozycje_wypozyczenia   -- termin przed Nowym Rokiem, zwrot już po nim
                          where wypozyczenie_id = w.id and data_zwrotu >= date_trunc('year', now()) - interval '6 years');
$$;


-- ---------------------------------------------------------------------
-- Widok: dostępny sprzęt w każdym oddziale (wyszukiwarka i strona WWW)
-- ---------------------------------------------------------------------
create view dostepnosc
with (security_invoker = true)
as
select
    s.lokalizacja                               as oddzial,
    o.nazwa                                     as oddzial_nazwa,
    s.typ,
    coalesce(s.cechy ->> 'rozmiar', s.cechy ->> 'dlugosc') as rozmiar,
    count(*)                                    as sztuk
from sprzet s
join oddzialy o on o.id = s.lokalizacja
where s.stan = 'dostepny'
group by s.lokalizacja, o.nazwa, s.typ, coalesce(s.cechy ->> 'rozmiar', s.cechy ->> 'dlugosc');


-- Widok: otwarte wypożyczenia po terminie
create view przeterminowane
with (security_invoker = true)
as
select
    w.id,
    w.oddzial,
    w.klient_imie,
    w.klient_nazwisko,
    w.klient_telefon,
    w.data_do,
    (current_date - w.data_do::date)            as dni_spoznienia,
    count(p.uid)                                as sztuk_niezwroconych
from wypozyczenia w
join pozycje_wypozyczenia p on p.wypozyczenie_id = w.id and p.data_zwrotu is null
where w.status = 'otwarte' and w.data_do < now()
group by w.id;


-- ---------------------------------------------------------------------
-- Dostęp: tylko klucz tajny (sb_secret_…, rola service_role), który znają aplikacja i serwer strony.
-- Klucz publiczny (rola anon) nie widzi niczego: tabele mają włączone RLS i żadnej reguły.
-- ---------------------------------------------------------------------
alter table oddzialy             enable row level security;
alter table sprzet               enable row level security;
alter table wypozyczenia         enable row level security;
alter table pozycje_wypozyczenia enable row level security;
alter table zamowienia           enable row level security;
alter table operacje             enable row level security;
alter table konta                enable row level security;
alter table klucze_dostepu       enable row level security;
alter table rezerwacje           enable row level security;

revoke all on all tables    in schema public from anon, authenticated;
revoke all on all sequences in schema public from anon, authenticated;
revoke all on function porzadki(), polacz_z_rezerwacja() from public, anon, authenticated;

grant usage on schema public to service_role;
grant select, insert, update, delete on all tables in schema public to service_role;
grant usage on sequence numery_rezerwacji to service_role;
grant execute on function porzadki() to service_role;
