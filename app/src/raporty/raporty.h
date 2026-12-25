// Konkretne raporty.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – każdy raport dziedziczy po abstrakcyjnej Raport;
//   - POLIMORFIZM   – każdy nadpisuje tytul(), nazwaPliku(), naglowki(), wiersze() (i podsumowanie()).

#pragma once

#include "raporty/raport.h"

// Otwarte wypożyczenia: id, klient, telefon, od, do, sprzęt (niezwrócony), kaucja
class RaportWypozyczen : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "wypozyczenia"
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
};

// Przeterminowane: id, klient, telefon, termin, dni spóźnienia, sprzęt, naliczona kara
class RaportPrzeterminowanych : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "przeterminowane"
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
    QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const override;   // suma kar
};

// Przychód: każde wypożyczenie zaczęte w wybranym okresie – data, id, za wypożyczenie, kary, razem
class RaportPrzychodu : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "przychod"
    bool maOkres() const override;
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
    QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const override;   // sumy i porównanie z poprzednim okresem
    std::vector<Slupek> wykres(const Wypozyczalnia& wypozyczalnia) const override;   // dniami, tygodniami albo miesiącami
};

// Popularność: każda sztuka – ile razy wypożyczona i ile przyniosła (cena + kary), od najpopularniejszej;
// w podsumowaniu to samo dla typów sprzętu
class RaportPopularnosci : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "popularnosc"
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
    QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const override;   // wg typów
};

// Stan magazynu: sprzęt, który jest w tym oddziale – typ × stan;
// w podsumowaniu nasz sprzęt znajdujący się w innych oddziałach
class RaportStanuMagazynu : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "stan_magazynu"
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
    QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const override;
};

// Czego nikt nie bierze: sztuki bez wypożyczenia w wybranym okresie, od najdłużej leżących
class RaportNieuzywanych : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "nieuzywany"
    bool maOkres() const override;
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
};

// Jakich rozmiarów najczęściej brakuje: przez ile dni wszystkie sztuki danego rozmiaru były u klientów
class RaportBrakow : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "brakujace_rozmiary"
    bool maOkres() const override;
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
    QStringList podsumowanie(const Wypozyczalnia& wypozyczalnia) const override;
};

// Kto ile obsłużył: wydane wypożyczenia i przyjęte zwroty każdego pracownika
class RaportPracownikow : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "pracownicy"
    bool maOkres() const override;
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
};

// Zamknięcia dnia: ile powinno być w kasie, ile było i jaka wyszła różnica
class RaportKasy : public Raport {
public:
    QString tytul() const override;
    QString nazwaPliku() const override;        // "zamkniecia_dnia"
    bool maOkres() const override;
    QStringList naglowki() const override;
    std::vector<Wiersz> wiersze(const Wypozyczalnia& wypozyczalnia) const override;
};
