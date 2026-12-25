-- =====================================================================
--  Zamknięcie bazy dla klucza publicznego. Do tej pory każdy, kto miał ten klucz,
--  mógł czytać i zmieniać wszystko, także nazwiska i telefony klientów.
--
--  Uruchomić dopiero, gdy wszystkie komputery mają aplikację 1.6.0 albo nowszą,
--  a w app/secrets.txt klucz tajny (sb_secret_…) – starsza aplikacja przestanie się łączyć.
--  Supabase -> SQL Editor -> wkleić cały plik -> Run (raz).
-- =====================================================================

begin;

drop policy aplikacja on oddzialy;
drop policy aplikacja on sprzet;
drop policy aplikacja on wypozyczenia;
drop policy aplikacja on pozycje_wypozyczenia;
drop policy aplikacja on zamowienia;
drop policy aplikacja on operacje;

revoke all on all tables    in schema public from anon, authenticated;
revoke all on all sequences in schema public from anon, authenticated;
revoke all on all functions in schema public from public, anon, authenticated;
grant execute on function porzadki() to service_role;

-- Tabele i funkcje dodane w przyszłości też od razu zamknięte
alter default privileges in schema public revoke all on tables    from anon, authenticated;
alter default privileges in schema public revoke all on sequences from anon, authenticated;
alter default privileges in schema public revoke all on functions from anon, authenticated;
alter default privileges revoke execute on functions from public;

commit;

-- Sprawdzenie: wynik ma być pusty. Każdy wiersz to tabela albo widok, które klucz publiczny nadal widzi.
select c.relname as nadal_otwarte
from pg_class c
join pg_namespace n on n.oid = c.relnamespace
where n.nspname = 'public' and c.relkind in ('r', 'v', 'm', 'p')
  and (has_table_privilege('anon', c.oid, 'select, insert, update, delete')
       or has_table_privilege('authenticated', c.oid, 'select, insert, update, delete')
       or has_any_column_privilege('anon', c.oid, 'select, insert, update'));
