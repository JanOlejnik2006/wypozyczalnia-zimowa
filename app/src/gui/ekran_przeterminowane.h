// Ekran Przeterminowane: wypożyczenia po terminie – klient, telefon, sprzęt, dni spóźnienia,
// kara naliczona do teraz. Dwuklik otwiera wypożyczenie na ekranie Zwrot. Liczba spóźnionych jest też na zakładce.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – karę liczy Wypozyczalnia przez StrategiaCeny& dla każdej sztuki.

#pragma once

#include <QWidget>

class QLabel;
class QTableWidget;
class Wypozyczalnia;

class EkranPrzeterminowane : public QWidget {
    Q_OBJECT

public:
    explicit EkranPrzeterminowane(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void odswiez();

signals:
    void otworz(const QString& idWypozyczenia);
    void ile(int spoznionych);

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    Wypozyczalnia& m_wypozyczalnia;

    QLabel* m_naglowek = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_podsumowanie = nullptr;
};
