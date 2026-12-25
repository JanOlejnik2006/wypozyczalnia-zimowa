// Klucz do danych klientów od strony okienek: przygotowanie przy starcie i kod zapasowy dla kierownika.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QString>
#include <optional>

#include "dane/szyfr.h"

class QWidget;
class SejfKluczy;

namespace KluczDanych {

struct Wynik {
    std::optional<Szyfr> szyfr;   // puste i bez błędu = system nie ma sejfu, dane zostają czytelne
    QString blad;                 // niepusty = nie można pracować
    QString ostrzezenie;
};

// Klucz z sejfu, nowy (pierwsze uruchomienie) albo z kodu zapasowego (nowy komputer), a potem szyfrowanie starych plików.
// pytac = false: bez okienek, np. przy zrzucie ekranu
Wynik przygotuj(SejfKluczy& sejf, const QString& folderDanych, bool pytac = true);

QString kartaZKodem(const Szyfr& szyfr);                 // HTML do wydruku
bool kodZapisany(const Szyfr& szyfr);                    // czy ktoś już zapisał kod tego klucza (dane/okno.ini)
void pokazKod(const Szyfr& szyfr, QWidget* rodzic);      // okienko: kod, „Kopiuj”, „Zapisz do pliku…”

}  // namespace KluczDanych
