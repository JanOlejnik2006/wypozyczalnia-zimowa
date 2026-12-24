// Ekran Inne oddziały: dostępny sprzęt w sieci, zamawianie do siebie i obsługa zamówień
// (wysłanie sprzętu do innego oddziału, przyjęcie dostawy). Działa tylko online.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – sprzęt innych oddziałów jako std::unique_ptr<Sprzet> (opisCech() różne dla każdego rodzaju).

#pragma once

#include <QWidget>
#include <memory>
#include <vector>

#include "model/sprzet.h"
#include "model/zamowienie.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class SiecOddzialow;
class Wypozyczalnia;

class EkranOddzialy : public QWidget {
    Q_OBJECT

public:
    explicit EkranOddzialy(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void ustawSiec(SiecOddzialow* siec);        // nullptr = serwer wyłączony
    void pobierz();                             // świeże dane z serwera; nic nie robi, gdy ekran jest schowany
    void obsluzTag(const QString& uid);         // zaznacza zamówienie zeskanowanej sztuki

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void pokazDostepne();
    void pokazZamowienia();
    void odswiezPrzyciski();
    const Sprzet* zaznaczonySprzet() const;
    const Zamowienie* zaznaczoneZamowienie() const;

    void zamow();
    void wyslij();
    void przyjmij();
    void anuluj();

    Wypozyczalnia& m_wypozyczalnia;
    SiecOddzialow* m_siec = nullptr;
    std::vector<std::unique_ptr<Sprzet>> m_dostepne;
    std::vector<Zamowienie> m_zamowienia;

    QLabel* m_stan = nullptr;
    QComboBox* m_typ = nullptr;
    QTableWidget* m_tabelaSprzetu = nullptr;
    QPushButton* m_zamow = nullptr;
    QTableWidget* m_tabelaZamowien = nullptr;
    QPushButton* m_wyslij = nullptr;
    QPushButton* m_przyjmij = nullptr;
    QPushButton* m_anuluj = nullptr;
};
