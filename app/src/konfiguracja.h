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
    bool serwerSzyfrowany() const;  // https albo ten sam komputer; inaczej klucz i dane klientów szłyby siecią otwarcie
    QString serwerUrl() const;      // "serwer_url"; pusty, gdy brak albo wzór z config.example.txt
    QString plikKlucza() const;     // "plik_klucza", domyślnie "secrets.txt" (tam supabase_klucz)

private:
    QMap<QString, QString> m_wartosci;
};
