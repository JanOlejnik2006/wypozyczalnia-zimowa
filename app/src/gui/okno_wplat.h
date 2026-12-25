// Wszystkie pieniądze jednego klienta: ile zapłacił, ile mu oddano i za co były kary.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class Wypozyczalnia;

class OknoWplat : public QDialog {
    Q_OBJECT

public:
    OknoWplat(const Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic = nullptr);
};
