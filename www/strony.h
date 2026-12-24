// Strony HTML: wspólny szablon (menu, stopka), sekcje, dokumenty (regulamin, prywatność…), style, skrypty, rysunki.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE    – Strony : Obsluga;
//   - ODCZYT Z PLIKU   – dane firmy z dane/firma.txt.
//
// Pliki z www/strona/ są wbudowane w program. W miejsce {{nazwa}}, {{nip}} itd. wchodzą dane firmy; czego brakuje,
// to na stronie jest [uzupełnij], a pasek u góry mówi, że to wersja pokazowa.

#pragma once

#include <QString>

#include "zapytanie.h"

class Konfiguracja;

class Strony : public Obsluga {
public:
    explicit Strony(const QString& folder = ":/strona", const QString& plikFirmy = "dane/firma.txt");

    // Ostatnia część serwera: na nieznany adres (oprócz /api/) odpowiada stroną „nie ma takiej strony”
    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

private:
    QByteArray plik(const QString& nazwa) const;
    QByteArray zloz(const QByteArray& sekcja, const QString& tytul, const QByteArray& tresc) const;

    QString m_folder;
    QString m_plikFirmy;
};
