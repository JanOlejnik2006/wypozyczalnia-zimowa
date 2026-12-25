// Rezerwacja wpisywana przy ladzie, gdy klient zadzwonił, albo zmiana terminu i sprzętu w tej, która już czeka.
// Od razu widać cenę i czy sprzętu wystarczy. Samo okienko niczego nie zapisuje – robi to ekran Rezerwacje.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

#include "model/rezerwacja.h"

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class Wypozyczalnia;

class OknoRezerwacji : public QDialog {
    Q_OBJECT

public:
    explicit OknoRezerwacji(const Wypozyczalnia& wypozyczalnia, const Rezerwacja* zmieniana = nullptr, QWidget* rodzic = nullptr);

    Rezerwacja::Dane dane() const;

private:
    void pokazRozmiary();
    void przelicz();   // cena, wolne sztuki i to, czy można zapisać
    int wolne(const Rezerwacja::Pozycja& pozycja) const;   // najmniej w całym terminie

    const Wypozyczalnia& m_wypozyczalnia;
    QString m_idZmienianej;
    QList<Rezerwacja::Pozycja> m_dostepne;   // rodzaje i rozmiary, które ma oddział
    QList<Rezerwacja::Pozycja> m_pozycje;

    QLineEdit* m_imie = nullptr;
    QLineEdit* m_nazwisko = nullptr;
    QLineEdit* m_telefon = nullptr;
    QDateEdit* m_od = nullptr;
    QSpinBox* m_dni = nullptr;
    QComboBox* m_godzina = nullptr;
    QComboBox* m_rodzaj = nullptr;
    QComboBox* m_rozmiar = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_cena = nullptr;
    QLabel* m_uwaga = nullptr;
    QPushButton* m_zapisz = nullptr;
};
