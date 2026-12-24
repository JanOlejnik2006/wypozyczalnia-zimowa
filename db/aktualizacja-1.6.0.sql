-- =====================================================================
--  Aktualizacja istniejącej bazy do wersji 1.6.0: konta klientów i rezerwacje ze strony WWW
--
--  Uruchomienie: Supabase -> SQL Editor -> wkleić cały plik -> Run (raz).
--  Nowa baza tego nie potrzebuje – wszystko jest już w schema.sql.
--  Dotychczasowe dane i dostęp aplikacji się nie zmieniają; stare tabele zamyka zamkniecie-dostepu.sql.
-- =====================================================================

begin;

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
-- Rezerwacje ze strony WWW: rodzaj i rozmiar, a konkretną sztukę wydaje oddział.
-- ---------------------------------------------------------------------
create sequence numery_rezerwacji start 100001;

create table rezerwacje (
    id            text primary key default 'R-' || nextval('numery_rezerwacji'),
    konto         uuid not null references konta(id) on delete cascade,
    oddzial       text not null references oddzialy(id),
    data_od       date not null,                  -- dzień odbioru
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

    check (data_do > data_od)
);

create index rezerwacje_konto on rezerwacje (konto);
create index rezerwacje_oddzial_status on rezerwacje (oddzial, status);

alter table wypozyczenia
    add column konto      uuid references konta(id) on delete set null,      -- konto klienta na stronie WWW
    add column rezerwacja text references rezerwacje(id) on delete set null; -- z której rezerwacji
create index wypozyczenia_konto on wypozyczenia (konto);

create trigger rezerwacje_zmieniono before update on rezerwacje for each row execute function ustaw_zmieniono();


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
-- Dostęp do kont i rezerwacji: tylko klucz tajny (sb_secret_…, rola service_role)
-- ---------------------------------------------------------------------
alter table konta      enable row level security;
alter table rezerwacje enable row level security;
revoke all on konta, rezerwacje from anon, authenticated;
revoke all on sequence numery_rezerwacji from anon, authenticated;
revoke all on function porzadki(), polacz_z_rezerwacja() from public, anon, authenticated;

grant usage on schema public to service_role;
grant select, insert, update, delete on all tables in schema public to service_role;
grant usage on sequence numery_rezerwacji to service_role;
grant execute on function porzadki() to service_role;

commit;
