// Dane w plikach tekstowych – "baza danych" programu.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – RepozytoriumPlikowe : Repozytorium;
//   - POLIMORFIZM   – nadpisuje wszystkie metody wczytaj/zapisz; cechy sprzętu zapisuje
//                     przez wirtualne Sprzet::cechyTekst() / ustawCechy();
//   - ODCZYT Z PLIKÓW TEKSTOWYCH i ZAPIS DO PLIKU.
//
// Format: jeden rekord w linii, pola rozdzielone ';', UTF-8. Puste linie i linie od '#' są pomijane.
//   sprzet.txt        uid;typ;nazwa;stan;oddzial;lokalizacja;cechy
//   klienci.txt       id;imie;nazwisko;telefon
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara
//   cennik.txt        typ;cena_dzien;kaucja;kara_dzien;kara_uszkodzenie;kara_zgubienie
//
// Dane robocze leżą w app/dane/ (poza repo). Przy pierwszym uruchomieniu przygotuj() kopiuje tam
// pliki z app/dane_przykladowe/ – testy nie zmieniają plików w repo.

#pragma once

#include <QStringList>

#include "dane/repozytorium.h"

class RepozytoriumPlikowe : public Repozytorium {
public:
    explicit RepozytoriumPlikowe(const QString& folderDanych = "dane",
                                 const QString& folderPrzykladowy = "dane_przykladowe");

    // Tworzy folder danych; brakujące pliki kopiuje z folderu przykładowego
    bool przygotuj(QString* blad = nullptr);

    QString opis() const override;

    bool wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& wynik, QString* blad = nullptr) override;
    bool wczytajKlientow(std::vector<Klient>& wynik, QString* blad = nullptr) override;
    bool wczytajWypozyczenia(std::vector<Wypozyczenie>& wynik, QString* blad = nullptr) override;
    bool wczytajCennik(Cennik& wynik, QString* blad = nullptr) override;

    bool zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& sprzet, QString* blad = nullptr) override;
    bool zapiszKlientow(const std::vector<Klient>& klienci, QString* blad = nullptr) override;
    bool zapiszWypozyczenia(const std::vector<Wypozyczenie>& wypozyczenia, QString* blad = nullptr) override;

private:
    QString sciezka(const QString& plik) const;   // folderDanych/plik

    // Linie rekordów (bez pustych i komentarzy), każda rozbita po ';'
    bool wczytajRekordy(const QString& plik, std::vector<QStringList>& rekordy, QString* blad) const;

    // Zapis całego pliku naraz (QSaveFile – przy błędzie stary plik zostaje)
    bool zapiszRekordy(const QString& plik, const std::vector<QStringList>& rekordy, QString* blad) const;

    QString m_folderDanych;
    QString m_folderPrzykladowy;
};
