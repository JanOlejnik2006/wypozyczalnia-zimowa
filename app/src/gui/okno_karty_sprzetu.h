// Karta sprzętu: dane jednej sztuki, ile razy była wypożyczona, ile przyniosła i cała historia z uwagami przy zwrocie.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – rodzaj i cechy podaje Sprzet&, okno nie zna klas pochodnych.

#pragma once

#include <QDialog>

class Sprzet;
class Wypozyczalnia;

class OknoKartySprzetu : public QDialog {
    Q_OBJECT

public:
    OknoKartySprzetu(const Wypozyczalnia& wypozyczalnia, const Sprzet& sztuka, QWidget* rodzic = nullptr);
};
