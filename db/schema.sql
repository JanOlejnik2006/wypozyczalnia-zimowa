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

    check (data_do > data_od)
);

create index wypozyczenia_status on wypozyczenia (status);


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
-- Dostęp (Row Level Security)
-- Aplikacja łączy się kluczem publicznym (rola anon) i ma pełny dostęp.
-- W prawdziwym wdrożeniu dostęp byłby ograniczony do zalogowanych pracowników.
-- ---------------------------------------------------------------------
alter table oddzialy             enable row level security;
alter table sprzet               enable row level security;
alter table wypozyczenia         enable row level security;
alter table pozycje_wypozyczenia enable row level security;
alter table zamowienia           enable row level security;
alter table operacje             enable row level security;

create policy aplikacja on oddzialy             for all to anon using (true) with check (true);
create policy aplikacja on sprzet               for all to anon using (true) with check (true);
create policy aplikacja on wypozyczenia         for all to anon using (true) with check (true);
create policy aplikacja on pozycje_wypozyczenia for all to anon using (true) with check (true);
create policy aplikacja on zamowienia           for all to anon using (true) with check (true);
create policy aplikacja on operacje             for all to anon using (true) with check (true);

-- Udostępnienie tabel i widoków przez API (Data API).
-- Potrzebne, gdy przy zakładaniu projektu nie zaznaczono
-- „Grant API access to new tables automatically”.
grant usage on schema public to anon;
grant select, insert, update, delete on all tables in schema public to anon;
