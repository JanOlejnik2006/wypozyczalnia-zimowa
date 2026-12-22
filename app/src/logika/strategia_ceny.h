// Sposób liczenia ceny wypożyczenia i kary za spóźnienie (taryfa).
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – StrategiaCeny (klucz(), nazwa(), cena(), karaZaSpoznienie() czysto wirtualne);
//   - KLASA WEWNĘTRZNA   – StrategiaCeny::Okres (od kiedy i na ile);
//   - DZIEDZICZENIE      – CenaDzienna : StrategiaCeny; CenaGodzinowa, CenaWeekendowa, CenaTygodniowa : CenaDzienna
//                          (kara za dzień spóźnienia wspólna, inna tylko cena);
//   - POLIMORFIZM        – Wypozyczalnia liczy ceny przez StrategiaCeny&, nie wiedząc, która to strategia.
//
// Gdy typ sprzętu nie ma w cenniku stawki danej taryfy, liczy się dla niego stawka dzienna.

#pragma once

#include <QDate>
#include <QString>

class Cennik;
class Sprzet;

class StrategiaCeny {
public:
    // Klasa wewnętrzna: okres wypożyczenia
    struct Okres {
        QDate od;       // pierwszy dzień
        int ile = 1;    // liczba dni, a w taryfie godzinowej – godzin (co najmniej 1)
    };

    explicit StrategiaCeny(const Cennik& cennik);
    virtual ~StrategiaCeny() = default;

    virtual QString klucz() const = 0;   // zapis w plikach, np. "dzienna"
    virtual QString nazwa() const = 0;   // do wyświetlenia, np. "Stawka dzienna"

    // true = okres liczony w godzinach
    virtual bool godzinowa() const;

    // Czy cennik ma stawki tej taryfy (choć dla jednego typu) – inaczej nie ma jej na liście do wyboru
    virtual bool dostepna() const;

    // Cena wypożyczenia jednej sztuki za podany okres
    virtual double cena(const Sprzet& sprzet, const Okres& okres) const = 0;

    // Kara za spóźnienie jednej sztuki (dniSpoznienia >= 0)
    virtual double karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const = 0;

    // Dopłata za przekroczone godziny w dniu zwrotu; domyślnie 0 (taryfy dzienne liczą całe dni)
    virtual double doplataZaGodziny(const Sprzet& sprzet, int godziny) const;

    // Wprost z cennika – wspólne dla wszystkich strategii
    double kaucja(const Sprzet& sprzet) const;
    double karaZaUszkodzenie(const Sprzet& sprzet) const;
    double karaZaZgubienie(const Sprzet& sprzet) const;

protected:
    const Cennik& m_cennik;
};

// Stawka dzienna × liczba dni; kara = kara_dzien × dni spóźnienia
class CenaDzienna : public StrategiaCeny {
public:
    using StrategiaCeny::StrategiaCeny;

    QString klucz() const override;   // "dzienna"
    QString nazwa() const override;   // "Stawka dzienna"
    double cena(const Sprzet& sprzet, const Okres& okres) const override;
    double karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const override;
};

// Stawka godzinowa × liczba godzin, ale nie więcej niż za cały dzień.
// Przekroczone godziny: ta sama stawka, najwyżej kara za dzień.
class CenaGodzinowa : public CenaDzienna {
public:
    using CenaDzienna::CenaDzienna;

    QString klucz() const override;   // "godzinowa"
    QString nazwa() const override;   // "Stawka godzinowa"
    bool godzinowa() const override;
    bool dostepna() const override;
    double cena(const Sprzet& sprzet, const Okres& okres) const override;
    double doplataZaGodziny(const Sprzet& sprzet, int godziny) const override;
};

// Soboty i niedziele po stawce weekendowej, pozostałe dni po dziennej
class CenaWeekendowa : public CenaDzienna {
public:
    using CenaDzienna::CenaDzienna;

    QString klucz() const override;   // "weekendowa"
    QString nazwa() const override;   // "Stawka weekendowa"
    bool dostepna() const override;
    double cena(const Sprzet& sprzet, const Okres& okres) const override;
};

// Każde pełne 7 dni po stawce tygodniowej, reszta po dziennej (reszta nie droższa niż tydzień)
class CenaTygodniowa : public CenaDzienna {
public:
    using CenaDzienna::CenaDzienna;

    QString klucz() const override;   // "tygodniowa"
    QString nazwa() const override;   // "Stawka tygodniowa"
    bool dostepna() const override;
    double cena(const Sprzet& sprzet, const Okres& okres) const override;
};
