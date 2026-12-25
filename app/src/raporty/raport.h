// Raport – zestawienie danych zapisywane do pliku tekstowego (i pokazywane w GUI).
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – tytul(), nazwaPliku(), naglowki(), wiersze() czysto wirtualne;
//   - KLASY WEWNĘTRZNE   – Raport::Wiersz (jeden wiersz tabeli raportu), Raport::Slupek (jeden słupek wykresu);
//   - DZIEDZICZENIE      – RaportWypozyczen, RaportPrzeterminowanych, RaportPrzychodu,
//                          RaportPopularnosci, RaportStanuMagazynu i pozostałe z raporty.h;
//   - POLIMORFIZM        – GUI trzyma listę std::unique_ptr<Raport> i woła zapisz() dla wybranego;
//   - RAPORT Z DZIAŁANIA PROGRAMU DO PLIKU TEKSTOWEGO – zapisz().
//
// Plik: <folder>/<nazwaPliku>_<yyyy-MM-dd_HHmmss>.txt (albo .csv dla Excela), data wg Zegar (symulowany czas).
// Treść: tytuł, oddział, data, tabela z wyrównanymi kolumnami, podsumowanie.

#pragma once

#include <QByteArray>
#include <QDate>
#include <QString>
#include <QStringList>
#include <vector>

class Wypozyczalnia;

class Raport {
public:
    // Klasa wewnętrzna: jeden wiersz tabeli raportu
    class Wiersz {
    public:
        explicit Wiersz(const QStringList& komorki);
        const QStringList& komorki() const;

    private:
        QStringList m_komorki;
    };

    // Klasa wewnętrzna: jeden słupek wykresu
    struct Slupek {
        QString etykieta;   // krótka, pod słupkiem: "24.12"
        QString opis;       // pełna, w podpowiedzi: "czwartek, 24 grudnia"
        double wartosc = 0.0;
    };

    virtual ~Raport() = default;

    virtual QString tytul() const = 0;          // "Aktualne wypożyczenia"
    virtual QString nazwaPliku() const = 0;     // "wypozyczenia" (bez daty i .txt)
    virtual QStringList naglowki() const = 0;   // nazwy kolumn
    virtual std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const = 0;

    // Linie pod tabelą, np. "Razem: 1250.00 zł"; domyślnie liczba wierszy
    virtual QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const;

    // Wykres nad podglądem w programie (kwoty w zł); pusty = ten raport go nie ma
    virtual std::vector<Slupek> wykres(const Wypozyczalnia& wypozyczalnia) const;

    // Raport za wybrany czas, np. przychód; nieważna data = bez ograniczenia z tej strony
    virtual bool maOkres() const;
    void ustawOkres(const QDate& od, const QDate& doDnia);

    // Cały raport jako tekst (to samo, co trafia do pliku)
    QString tekst(const Wypozyczalnia& wypozyczalnia) const;

    // Zapis do pliku; sciezka – gdzie zapisano
    bool zapisz(const Wypozyczalnia& wypozyczalnia, const QString& folder = "raporty",
                QString* sciezka = nullptr, QString* blad = nullptr) const;
    // Ta sama tabela dla Excela: średniki i przecinki w kwotach, jak w polskich ustawieniach
    QByteArray csv(const Wypozyczalnia& wypozyczalnia) const;
    bool zapiszCsv(const Wypozyczalnia& wypozyczalnia, const QString& folder = "raporty",
                   QString* sciezka = nullptr, QString* blad = nullptr) const;

protected:
    bool wOkresie(const QDate& dzien) const;
    QDate od() const { return m_od; }
    QDate doDnia() const { return m_do; }

private:
    bool zapiszPlik(const Wypozyczalnia& wypozyczalnia, const QByteArray& tresc, const QString& rozszerzenie,
                    const QString& folder, QString* sciezka, QString* blad) const;

    QDate m_od;
    QDate m_do;
};
