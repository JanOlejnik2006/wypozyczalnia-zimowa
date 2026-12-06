// Rodzaje sprzętu – klasy pochodne Sprzet, każda z własnymi cechami.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – każda klasa dziedziczy po abstrakcyjnej Sprzet;
//   - POLIMORFIZM   – każda nadpisuje (override) typ(), cechyTekst(), ustawCechy(), opisCech().
//
// Cechy w pliku (sprzet.txt):
//   narty      dlugosc=170,din=8
//   snowboard  dlugosc=155
//   buty       rozmiar=42
//   kask       rozmiar=M
//   kijki      dlugosc=120

#pragma once

#include "model/sprzet.h"

class Narty : public Sprzet {
public:
    using Sprzet::Sprzet;

    QString typ() const override;          // "narty"
    QString cechyTekst() const override;
    bool ustawCechy(const QString& tekst) override;
    QString opisCech() const override;     // "170 cm, DIN 8"

    int dlugosc() const;                   // cm
    double din() const;                    // ustawienie wiązań
    void ustawDlugosc(int cm);
    void ustawDin(double din);

private:
    int m_dlugosc = 0;
    double m_din = 0.0;
};

class Snowboard : public Sprzet {
public:
    using Sprzet::Sprzet;

    QString typ() const override;          // "snowboard"
    QString cechyTekst() const override;
    bool ustawCechy(const QString& tekst) override;
    QString opisCech() const override;     // "155 cm"

    int dlugosc() const;
    void ustawDlugosc(int cm);

private:
    int m_dlugosc = 0;
};

class Buty : public Sprzet {
public:
    using Sprzet::Sprzet;

    QString typ() const override;          // "buty"
    QString cechyTekst() const override;
    bool ustawCechy(const QString& tekst) override;
    QString opisCech() const override;     // "rozmiar 42"

    int rozmiar() const;                   // EU
    void ustawRozmiar(int rozmiar);

private:
    int m_rozmiar = 0;
};

class Kask : public Sprzet {
public:
    using Sprzet::Sprzet;

    QString typ() const override;          // "kask"
    QString cechyTekst() const override;
    bool ustawCechy(const QString& tekst) override;
    QString opisCech() const override;     // "rozmiar M"

    QString rozmiar() const;               // "S", "M", "L", "XL"
    void ustawRozmiar(const QString& rozmiar);

private:
    QString m_rozmiar;
};

class Kijki : public Sprzet {
public:
    using Sprzet::Sprzet;

    QString typ() const override;          // "kijki"
    QString cechyTekst() const override;
    bool ustawCechy(const QString& tekst) override;
    QString opisCech() const override;     // "120 cm"

    int dlugosc() const;
    void ustawDlugosc(int cm);

private:
    int m_dlugosc = 0;
};
