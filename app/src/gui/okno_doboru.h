// Dobór rozmiaru po wzroście i stopie: co z wolnego sprzętu pasuje. Miary można zapisać przy kliencie.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QTableWidget;
class Wypozyczalnia;

class OknoDoboru : public QDialog {
    Q_OBJECT

public:
    // idKlienta – pusty = bez zapisywania miar
    OknoDoboru(Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic = nullptr);

private:
    void pokaz();
    void zamknij();   // zapisuje miary, gdy zaznaczono

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idKlienta;
    QComboBox* m_co = nullptr;
    QDoubleSpinBox* m_wzrost = nullptr;
    QDoubleSpinBox* m_stopa = nullptr;
    QDoubleSpinBox* m_but = nullptr;
    QLineEdit* m_din = nullptr;
    QCheckBox* m_zapisz = nullptr;
    QTableWidget* m_tabela = nullptr;
};
