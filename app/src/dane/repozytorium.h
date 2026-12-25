// Repozytorium – skąd program bierze dane i gdzie je zapisuje.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – wszystkie metody wczytaj/zapisz są czysto wirtualne;
//   - DZIEDZICZENIE      – RepozytoriumPlikowe : Repozytorium (po MVP: RepozytoriumSupabase);
//   - POLIMORFIZM        – Wypozyczalnia używa tylko Repozytorium&, nie wie, czy dane są w plikach.
//
// Każda zmiana w Wypozyczalnia jest od razu zapisywana (zapisz…).

#pragma once

#include <QString>
#include <QStringList>
#include <memory>
#include <vector>

#include "model/cennik.h"
#include "model/klient.h"
#include "model/oddzial.h"
#include "model/platnosc.h"
#include "model/pracownik.h"
#include "model/sprzet.h"
#include "model/wypozyczenie.h"

// Proste listy zaplecza (logika/zaplecze.h): wiersz = lista pól, kolumny opisane w repozytorium_plikowe_zaplecze.cpp
enum class Tabela { Odlozone, Serwis, Zamkniecia, Notatka };

class Repozytorium {
public:
    virtual ~Repozytorium() = default;

    // Opis do paska stanu / komunikatów, np. "pliki: dane/"
    virtual QString opis() const = 0;

    // Wczytanie – wynik zastępuje zawartość podanego kontenera; false + blad przy błędzie
    virtual bool wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& wynik, QString* blad = nullptr) = 0;
    virtual bool wczytajKlientow(std::vector<Klient>& wynik, QString* blad = nullptr) = 0;
    virtual bool wczytajWypozyczenia(std::vector<Wypozyczenie>& wynik, QString* blad = nullptr) = 0;
    virtual bool wczytajCennik(Cennik& wynik, QString* blad = nullptr) = 0;
    virtual bool wczytajPracownikow(std::vector<Pracownik>& wynik, QString* blad = nullptr) = 0;   // pusta lista = błąd
    virtual bool wczytajOddzialy(std::vector<Oddzial>& wynik, QString* blad = nullptr) = 0;        // dla strony WWW

    virtual bool wczytajPlatnosci(std::vector<Platnosc>& wynik, QString* blad = nullptr) = 0;
    virtual bool wczytajTabele(Tabela tabela, std::vector<QStringList>& wynik, QString* blad = nullptr) = 0;

    // Zapis – całe kolekcje
    virtual bool zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& sprzet, QString* blad = nullptr) = 0;
    virtual bool zapiszKlientow(const std::vector<Klient>& klienci, QString* blad = nullptr) = 0;
    virtual bool zapiszWypozyczenia(const std::vector<Wypozyczenie>& wypozyczenia, QString* blad = nullptr) = 0;
    virtual bool zapiszPlatnosci(const std::vector<Platnosc>& platnosci, QString* blad = nullptr) = 0;
    virtual bool zapiszCennik(const Cennik& cennik, QString* blad = nullptr) = 0;
    virtual bool zapiszPracownikow(const std::vector<Pracownik>& pracownicy, QString* blad = nullptr) = 0;
    virtual bool zapiszOddzialy(const std::vector<Oddzial>& oddzialy, QString* blad = nullptr) = 0;
    virtual bool zapiszTabele(Tabela tabela, const std::vector<QStringList>& wiersze, QString* blad = nullptr) = 0;
};
