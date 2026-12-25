// Okno z danymi klienta: nowy klient albo poprawka, osoba albo grupa (szkoła na jednej umowie). Wspólne dla ekranów Wypożyczenie i Klienci.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QCheckBox;
class QFormLayout;
class QLineEdit;
class QSpinBox;
class Wypozyczalnia;

class OknoKlienta : public QDialog {
    Q_OBJECT

public:
    // idKlienta – kogo poprawić; pusty = nowy klient
    OknoKlienta(Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic = nullptr);

    bool istnial() const;        // klient był już na liście i wybrano jego zamiast dodawać drugi raz
    QString idKlienta() const;   // po zatwierdzeniu także nowego

private:
    void pokazPola();   // osoba albo grupa
    void zapisz();   // okno zostaje otwarte, dopóki dane są błędne

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idKlienta;
    bool m_istnial = false;
    QLineEdit* m_imie = nullptr;
    QLineEdit* m_nazwisko = nullptr;
    QLineEdit* m_telefon = nullptr;
    QCheckBox* m_grupa = nullptr;
    QLineEdit* m_opiekun = nullptr;
    QSpinBox* m_wzrost = nullptr;
    QLineEdit* m_but = nullptr;
    QLineEdit* m_din = nullptr;
    QFormLayout* m_uklad = nullptr;
};
