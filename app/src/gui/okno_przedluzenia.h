// Przedłużenie wypożyczenia: na ile, do kiedy i jaka dopłata – zanim cokolwiek się zapisze.
// Ostrzega, gdy przedłużany sprzęt jest odłożony do rezerwacji ze strony WWW.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – dopłatę liczy Wypozyczalnia przez StrategiaCeny&.

#pragma once

#include <QDialog>
#include <QString>

#include "model/platnosc.h"

class PasekPlatnosci;
class QLabel;
class QSpinBox;
class Wypozyczalnia;

class OknoPrzedluzenia : public QDialog {
    Q_OBJECT

public:
    OknoPrzedluzenia(const Wypozyczalnia& wypozyczalnia, const QString& idWypozyczenia, int najwiecej,
                     QWidget* rodzic = nullptr);

    int ile() const;   // dni, a w taryfie godzinowej godzin
    FormaPlatnosci forma() const;

private:
    void przelicz();

    const Wypozyczalnia& m_wypozyczalnia;
    QString m_id;
    QSpinBox* m_ile = nullptr;
    QLabel* m_termin = nullptr;
    QLabel* m_doplata = nullptr;
    QLabel* m_rezerwacje = nullptr;
    PasekPlatnosci* m_platnosc = nullptr;
};
