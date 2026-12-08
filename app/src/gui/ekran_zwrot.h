// Ekran Zwrot: skan sprzętu → jego wypożyczenie i pozycje, zwrot (z uszkodzeniem albo bez),
// zgłoszenie zgubienia, przedłużenie, rozliczenie kar z kaucją.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – kary liczy Wypozyczalnia przez StrategiaCeny&.
//
// Zeskanowane tagi przychodzą z okna głównego (obsluzTag), tylko gdy ten ekran jest widoczny.

#pragma once

#include <QWidget>

#include "logika/wypozyczalnia.h"

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;

class EkranZwrot : public QWidget {
    Q_OBJECT

public:
    explicit EkranZwrot(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    // Zeskanowany tag: pokazuje wypożyczenie tej sztuki i zaznacza ją do zwrotu
    void obsluzTag(const QString& uid);

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void odswiez();
    QString zaznaczonyUid() const;
    void zwroc();
    void zglosZgubienie();
    void przedluz();
    // Rozliczenie zwrotu albo zgubienia; rodzaj: "zwrócony", "zwrócony uszkodzony", "zgubiony"
    void pokazWynik(const QString& nazwa, const QString& rodzaj, const Wypozyczalnia::WynikZwrotu& wynik);

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idWypozyczenia;   // pokazywane wypożyczenie (zostaje po zamknięciu, żeby było widać rozliczenie)
    QString m_uid;              // ostatnio zeskanowana sztuka

    QLabel* m_naglowek = nullptr;
    QLabel* m_szczegoly = nullptr;
    QTableWidget* m_tabela = nullptr;
    QCheckBox* m_uszkodzony = nullptr;
    QPushButton* m_zwroc = nullptr;
    QPushButton* m_zgubiony = nullptr;
    QPushButton* m_przedluz = nullptr;
    QLabel* m_wynik = nullptr;
};
