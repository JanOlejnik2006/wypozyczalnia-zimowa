// Ekran Dziś – pierwszy po zalogowaniu: rezerwacje do wydania, wypożyczenia, które mają dziś wrócić, spóźnione
// i krótkie podsumowanie dnia. Dwuklik od razu przechodzi do wydania albo zwrotu.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QWidget>

class QGroupBox;
class QLabel;
class QTableWidget;
class Rezerwacja;
class Wypozyczalnia;

class EkranDzis : public QWidget {
    Q_OBJECT

public:
    explicit EkranDzis(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void odswiez();

signals:
    void otworz(const QString& idWypozyczenia);
    void wydaj(const Rezerwacja& rezerwacja);

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    QString podsumowanie() const;   // ile dziś wydano i przyjęto, przychód, wolny sprzęt

    Wypozyczalnia& m_wypozyczalnia;

    QLabel* m_naglowek = nullptr;
    QLabel* m_podsumowanie = nullptr;
    QGroupBox* m_grupaWydania = nullptr;
    QGroupBox* m_grupaZwroty = nullptr;
    QGroupBox* m_grupaSpoznione = nullptr;
    QTableWidget* m_wydania = nullptr;
    QTableWidget* m_zwroty = nullptr;
    QTableWidget* m_spoznione = nullptr;
};
