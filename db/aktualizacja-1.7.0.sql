-- =====================================================================
--  Aktualizacja istniejącej bazy do wersji 1.7.0: rezerwacje przez telefon i godzina odbioru
--
--  Uruchomienie: Supabase -> SQL Editor -> wkleić cały plik -> Run (raz).
--  Nowa baza tego nie potrzebuje – wszystko jest już w schema.sql.
--  Dotychczasowe rezerwacje się nie zmieniają.
-- =====================================================================

alter table rezerwacje
    alter column konto drop not null,             -- puste: klient zadzwonił, rezerwację wpisał oddział
    add column klient_imie     text,              -- dane klienta bez konta
    add column klient_nazwisko text,
    add column klient_telefon  text,
    add column godzina         time,              -- o której klient chce przyjść; puste = nie wie
    add check (konto is not null or klient_nazwisko is not null);
