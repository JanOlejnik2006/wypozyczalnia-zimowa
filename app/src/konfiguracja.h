// Konfiguracja stanowiska z config.txt (linie "klucz=wartość", '#' = komentarz).
// Wzór pliku: config.example.txt.
//
// Wymagania prowadzącego: – (odczyt ustawień; dane programu czyta Repozytorium)

#pragma once

#include <QMap>
#include <QString>

class Konfiguracja {
public:
    // false + blad, gdy nie da się otworzyć pliku (wtedy obowiązują wartości domyślne)
    bool wczytaj(const QString& plik = "config.txt", QString* blad = nullptr);

    QString wartosc(const QString& klucz, const QString& domyslna = {}) const;

    QString oddzial() const;        // "oddzial", domyślnie pusty
    QString portCzytnika() const;   // "port_czytnika", domyślnie "auto"

private:
    QMap<QString, QString> m_wartosci;
};
