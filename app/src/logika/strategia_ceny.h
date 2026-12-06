// Sposób liczenia ceny wypożyczenia i kary za spóźnienie.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – StrategiaCeny (nazwa(), cena(), karaZaSpoznienie() czysto wirtualne);
//   - DZIEDZICZENIE      – CenaDzienna : StrategiaCeny;
//   - POLIMORFIZM        – Wypozyczalnia liczy ceny przez StrategiaCeny&, nie wiedząc, która to strategia
//                          (po MVP można dodać np. stawki weekendowe/tygodniowe bez zmian w Wypozyczalnia).

#pragma once

#include <QString>

class Cennik;
class Sprzet;

class StrategiaCeny {
public:
    explicit StrategiaCeny(const Cennik& cennik);
    virtual ~StrategiaCeny() = default;

    virtual QString nazwa() const = 0;

    // Cena wypożyczenia jednej sztuki na podaną liczbę dni (dni >= 1)
    virtual double cena(const Sprzet& sprzet, int dni) const = 0;

    // Kara za spóźnienie jednej sztuki (dniSpoznienia >= 0)
    virtual double karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const = 0;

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

    QString nazwa() const override;   // "Stawka dzienna"
    double cena(const Sprzet& sprzet, int dni) const override;
    double karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const override;
};
