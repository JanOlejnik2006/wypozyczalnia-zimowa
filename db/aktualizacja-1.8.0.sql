-- =====================================================================
--  Aktualizacja istniejącej bazy do wersji 1.8.0: logowanie na stronie kluczem dostępu (passkey)
--
--  Uruchomienie: Supabase -> SQL Editor -> wkleić cały plik -> Run (raz).
--  Nowa baza tego nie potrzebuje – wszystko jest już w schema.sql.
--  Bez tego strona działa jak dotąd, tylko bez przycisku „Zaloguj się kluczem dostępu”.
-- =====================================================================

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

alter table klucze_dostepu enable row level security;
revoke all on klucze_dostepu from anon, authenticated;
grant select, insert, update, delete on klucze_dostepu to service_role;
