// Ekran Przeterminowane: wypożyczenia po terminie – klient, telefon, sprzęt, dni spóźnienia,
// kara naliczona do dziś. Odświeża się po zmianie daty w symulacji czasu.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – karę liczy StrategiaCeny& dla każdej sztuki przez Sprzet&.

#pragma once

#include <QWidget>

class QLabel;
class QTableWidget;
class Wypozyczalnia;

class EkranPrzeterminowane : public QWidget {
    Q_OBJECT

public:
    explicit EkranPrzeterminowane(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void odswiez();

    Wypozyczalnia& m_wypozyczalnia;

    QLabel* m_naglowek = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_podsumowanie = nullptr;
};
