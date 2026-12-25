// Cennik, komplety, drobne naprawy, zasady (stały klient, przeglądy, blokada), telefon i godziny otwarcia oddziału.
// Tylko dla kierownika. Strona WWW czyta te same pliki, więc zmiana jest widoczna także dla klientów.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <vector>

#include "model/cennik.h"
#include "model/oddzial.h"

class QCheckBox;
class QDoubleSpinBox;
class QLineEdit;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTimeEdit;
class Wypozyczalnia;

class OknoCennika : public QDialog {
    Q_OBJECT

public:
    explicit OknoCennika(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

private:
    QWidget* zakladkaStawek();
    QWidget* zakladkaKompletow();
    QWidget* zakladkaNapraw();
    QWidget* zakladkaZasad();
    QWidget* zakladkaGodzin();
    QWidget* zPrzyciskami(QTableWidget* tabela);   // tabela, w której można dodawać i usuwać wiersze

    // Odczyt z pól; false + blad (i zakładka z błędem na wierzchu), gdy coś jest wpisane źle
    bool odczytaj(Cennik& cennik, QString& blad);
    bool odczytajGodziny(Oddzial& oddzial, QString& blad);
    void zapisz();

    struct Dzien {
        QCheckBox* otwarte = nullptr;
        QTimeEdit* od = nullptr;
        QTimeEdit* doGodziny = nullptr;
    };

    Wypozyczalnia& m_wypozyczalnia;
    QTabWidget* m_zakladki = nullptr;
    QTableWidget* m_stawki = nullptr;
    QTableWidget* m_komplety = nullptr;
    QTableWidget* m_naprawy = nullptr;
    QDoubleSpinBox* m_zwrotObcy = nullptr;
    QDoubleSpinBox* m_sprowadzenie = nullptr;
    QSpinBox* m_stalyOd = nullptr;
    QDoubleSpinBox* m_stalyRabat = nullptr;
    QSpinBox* m_przegladCo = nullptr;
    QSpinBox* m_blokada = nullptr;
    QLineEdit* m_telefon = nullptr;
    std::vector<Dzien> m_dni;
    QLineEdit* m_swieta = nullptr;
};
