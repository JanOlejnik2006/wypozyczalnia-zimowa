-- Usuwa całą bazę projektu, żeby można było od nowa uruchomić schema.sql
-- i dane_przykladowe.sql.  UWAGA: kasuje wszystkie dane na serwerze.

drop view  if exists przeterminowane;
drop view  if exists dostepnosc;
drop table if exists operacje;
drop table if exists zamowienia;
drop table if exists pozycje_wypozyczenia;
drop table if exists wypozyczenia;
drop table if exists rezerwacje;
drop table if exists konta;
drop table if exists sprzet;
drop table if exists oddzialy;
drop sequence if exists numery_rezerwacji;
drop function if exists polacz_z_rezerwacja();
drop function if exists porzadki();
drop function if exists ustaw_zmieniono();
