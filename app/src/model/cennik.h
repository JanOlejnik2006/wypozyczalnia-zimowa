// Cennik – stawki dla każdego typu sprzętu, wczytywane z pliku.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Cennik::Stawka (stawki jednego typu sprzętu).
//
// Plik cennik.txt: typ;cena_dzien;kaucja;kara_dzien;kara_uszkodzenie;kara_zgubienie
//   kara_dzien – za każdy dzień spóźnienia (za sztukę)

#pragma once

#include <QMap>
#include <QString>
#include <QStringList>

class Cennik {
public:
    // Klasa wewnętrzna: stawki jednego typu sprzętu (kwoty w zł)
    struct Stawka {
        double cenaDzien = 0.0;
        double kaucja = 0.0;
        double karaDzien = 0.0;
        double karaUszkodzenie = 0.0;
        double karaZgubienie = 0.0;
    };

    void ustaw(const QString& typ, const Stawka& stawka);
    bool zawiera(const QString& typ) const;
    Stawka stawka(const QString& typ) const;   // dla nieznanego typu – same zera
    QStringList typy() const;
    bool pusty() const;

private:
    QMap<QString, Stawka> m_stawki;   // typ → stawki
};
