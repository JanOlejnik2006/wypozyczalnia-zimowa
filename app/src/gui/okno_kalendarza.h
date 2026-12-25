// Kalendarz na tydzień: ile sztuk każdego rodzaju i rozmiaru zostaje wolnych w kolejnych dniach, po odjęciu
// wypożyczonych i zarezerwowanych. Szukanie filtruje rodzaj albo rozmiar.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDate>
#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class OknoKalendarza : public QDialog {
    Q_OBJECT

public:
    explicit OknoKalendarza(const Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

private:
    void pokaz();
    void filtruj();

    static constexpr int DNI = 7;
    const Wypozyczalnia& m_wypozyczalnia;
    QDate m_od;
    QLineEdit* m_szukaj = nullptr;
    QLabel* m_okres = nullptr;
    QPushButton* m_wczesniej = nullptr;
    QTableWidget* m_tabela = nullptr;
};
