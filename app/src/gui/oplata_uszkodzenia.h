// Pytanie o opłatę za uszkodzony sprzęt – wspólne dla zwrotu u siebie i z innego oddziału.
// Drobną naprawę wybiera się z listy (naprawy.txt), wtedy kwota wpisuje się sama.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

#include "model/cennik.h"

class QComboBox;
class QDoubleSpinBox;
class Sprzet;

class OknoOplaty : public QDialog {
    Q_OBJECT

public:
    // zCennika – najwyższa kwota; niższa, gdy naprawa kosztuje mniej (tak obiecuje regulamin)
    OknoOplaty(const Sprzet& sztuka, const Cennik& cennik, double zCennika, QWidget* rodzic = nullptr);

    double kwota() const;
    QString usterka() const;   // z listy albo wpisana; może być pusta

private:
    QComboBox* m_usterka = nullptr;
    QDoubleSpinBox* m_kwota = nullptr;
};
