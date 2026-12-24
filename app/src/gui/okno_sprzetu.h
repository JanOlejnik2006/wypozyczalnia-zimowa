// Okno nowego sprzętu: UID naklejki (skan albo wpisany), typ, nazwa i cechy.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - DZIEDZICZENIE i POLIMORFIZM – OknoSprzetu : QDialog, OdbiorcaSkanu.

#pragma once

#include <QDialog>

#include "gui/odbiorca_skanu.h"

class QComboBox;
class QLineEdit;
class Wypozyczalnia;

class OknoSprzetu : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    // uid – zeskanowana naklejka; pusty = jeszcze nie zeskanowano
    OknoSprzetu(Wypozyczalnia& wypozyczalnia, const QString& uid, QWidget* rodzic = nullptr);

    QString uid() const;
    bool przyjmijSkan(const QString& uid) override;

private:
    void zapisz();   // okno zostaje otwarte, dopóki dane są błędne

    Wypozyczalnia& m_wypozyczalnia;
    QLineEdit* m_uid = nullptr;
    QComboBox* m_typ = nullptr;
    QLineEdit* m_nazwa = nullptr;
    QLineEdit* m_cechy = nullptr;
};
