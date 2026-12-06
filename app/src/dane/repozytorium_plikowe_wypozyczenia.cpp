// RepozytoriumPlikowe – część Mateusza: klienci, wypożyczenia, pozycje.
// Przygotowanie folderu, odczyt/zapis rekordów, sprzęt i cennik: repozytorium_plikowe.cpp (Jan).
//
// Do użycia z tamtego pliku (prywatne pomocnicze klasy):
//   wczytajRekordy(plik, liczbaPol, rekordy, blad)  – rekordy z numerami linii, bez komentarzy
//   zapiszRekordy(plik, "kolumny;…", rekordy, blad) – zapis całego pliku naraz
//   liczba(tekst, wynik), kwota(wartosc), opisBledu(plik, rekord, opis)
//
// Formaty (daty yyyy-MM-dd, kwoty z kropką):
//   klienci.txt       id;imie;nazwisko;telefon
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara
//
// TYMCZASOWE zaślepki – do zastąpienia właściwym kodem (Mateusz).

#include "dane/repozytorium_plikowe.h"

bool RepozytoriumPlikowe::wczytajKlientow(std::vector<Klient>& /*wynik*/, QString* blad)
{
    if (blad) *blad = "odczyt klienci.txt jeszcze nie zrobiony";
    return false;
}

bool RepozytoriumPlikowe::zapiszKlientow(const std::vector<Klient>& /*klienci*/, QString* blad)
{
    if (blad) *blad = "zapis klienci.txt jeszcze nie zrobiony";
    return false;
}

bool RepozytoriumPlikowe::wczytajWypozyczenia(std::vector<Wypozyczenie>& /*wynik*/, QString* blad)
{
    if (blad) *blad = "odczyt wypozyczenia.txt i pozycje.txt jeszcze nie zrobiony";
    return false;
}

bool RepozytoriumPlikowe::zapiszWypozyczenia(const std::vector<Wypozyczenie>& /*wypozyczenia*/, QString* blad)
{
    if (blad) *blad = "zapis wypozyczenia.txt i pozycje.txt jeszcze nie zrobiony";
    return false;
}
