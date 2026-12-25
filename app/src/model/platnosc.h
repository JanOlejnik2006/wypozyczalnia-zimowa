// Płatność – pieniądze przyjęte od klienta (kwota dodatnia) albo mu oddane (ujemna), razem z kaucją.
//
// Wymagania prowadzącego: – (zwykła klasa modelu danych)
//
// Plik platnosci.txt: czas;wypozyczenie;kwota;forma;opis;pracownik      forma: gotowka / karta

#pragma once

#include <QDateTime>
#include <QString>

enum class FormaPlatnosci { Gotowka, Karta };

inline QString formaNaTekst(FormaPlatnosci forma) { return forma == FormaPlatnosci::Karta ? "karta" : "gotowka"; }
inline QString formaDoWyswietlenia(FormaPlatnosci forma) { return forma == FormaPlatnosci::Karta ? "karta" : "gotówka"; }

struct Platnosc {
    QDateTime czas;
    QString wypozyczenie;   // ID
    double kwota = 0.0;
    FormaPlatnosci forma = FormaPlatnosci::Gotowka;
    QString opis;           // "wypożyczenie", "przedłużenie", "rozliczenie kaucji"
    QString pracownik;
};
