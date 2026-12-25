// Przedłużenie kilku wypożyczeń naraz, np. gdy cały wyjazd zostaje dzień dłużej. Tylko wypożyczenia na dni.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <QSet>

class PasekPlatnosci;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class Wypozyczalnia;

class OknoPrzedluzeniaKilku : public QDialog {
    Q_OBJECT

public:
    explicit OknoPrzedluzeniaKilku(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    int przedluzone() const;   // ile wypożyczeń przedłużono

private:
    void pokazListe();
    void przelicz();
    void przedluz();

    Wypozyczalnia& m_wypozyczalnia;
    QSet<QString> m_wybrane;   // ID; zostają zaznaczone także po zmianie szukanego tekstu
    int m_przedluzone = 0;
    QLineEdit* m_szukaj = nullptr;
    QTableWidget* m_tabela = nullptr;
    QSpinBox* m_dni = nullptr;
    QLabel* m_doplata = nullptr;
    PasekPlatnosci* m_platnosc = nullptr;
    QPushButton* m_przedluz = nullptr;
};
