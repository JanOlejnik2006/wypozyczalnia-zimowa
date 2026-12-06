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

#include <QSet>

namespace {

const char* PLIK_KLIENTOW = "klienci.txt";

}  // namespace

// ------------------------------------------------------------------ klienci

bool RepozytoriumPlikowe::wczytajKlientow(std::vector<Klient>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_KLIENTOW, 4, rekordy, blad)) {
        return false;
    }

    std::vector<Klient> klienci;
    QSet<QString> identyfikatory;
    for (const Rekord& rekord : rekordy) {
        const QString& id = rekord.pola[0];
        if (id.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "brak identyfikatora klienta");
            return false;
        }
        if (identyfikatory.contains(id)) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "klient „" + id + "” występuje drugi raz");
            return false;
        }
        if (rekord.pola[2].isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "brak nazwiska");
            return false;
        }
        identyfikatory.insert(id);
        klienci.emplace_back(id, rekord.pola[1], rekord.pola[2], rekord.pola[3]);
    }

    wynik = std::move(klienci);
    return true;
}

bool RepozytoriumPlikowe::zapiszKlientow(const std::vector<Klient>& klienci, QString* blad)
{
    std::vector<QStringList> rekordy;
    for (const Klient& klient : klienci) {
        rekordy.push_back({klient.id(), klient.imie(), klient.nazwisko(), klient.telefon()});
    }
    return zapiszRekordy(PLIK_KLIENTOW, "id;imie;nazwisko;telefon", rekordy, blad);
}

// ------------------------------------------------------------------ wypożyczenia i pozycje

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
