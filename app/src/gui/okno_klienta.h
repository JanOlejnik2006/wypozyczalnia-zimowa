// Okno z danymi klienta: nowy klient albo poprawka. Wspólne dla ekranów Wypożyczenie i Klienci.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QLineEdit;
class Wypozyczalnia;

class OknoKlienta : public QDialog {
    Q_OBJECT

public:
    // idKlienta – kogo poprawić; pusty = nowy klient
    OknoKlienta(Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic = nullptr);

    bool istnial() const;        // klient był już na liście i wybrano jego zamiast dodawać drugi raz
    QString idKlienta() const;   // po zatwierdzeniu także nowego

private:
    void zapisz();   // okno zostaje otwarte, dopóki dane są błędne

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idKlienta;
    bool m_istnial = false;
    QLineEdit* m_imie = nullptr;
    QLineEdit* m_nazwisko = nullptr;
    QLineEdit* m_telefon = nullptr;
};
