// Polskie napisy na gotowych przyciskach Qt (OK, Anuluj, Tak, Nie…). Qt nie ma tłumaczenia na każdym systemie,
// a tych kilku słów nie warto dołączać w osobnym pliku.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE i POLIMORFIZM – PolskiePrzyciski : QTranslator, nadpisuje translate() i isEmpty().

#pragma once

#include <QTranslator>

class PolskiePrzyciski : public QTranslator {
    Q_OBJECT

public:
    using QTranslator::QTranslator;

    bool isEmpty() const override;
    QString translate(const char* kontekst, const char* tekst, const char* uwaga = nullptr, int n = -1) const override;
};
