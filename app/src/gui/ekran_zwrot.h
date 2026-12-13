// Ekran Zwrot: skan sprzętu → jego wypożyczenie i pozycje, zwrot (z uszkodzeniem albo bez),
// zgłoszenie zgubienia, przedłużenie, rozliczenie kar z kaucją.
//
// Kilka sztuk naraz: każda niezwrócona sztuka ma w tabeli pole „Zwrot” (i „Uszkodzony”).
// Skan zaznacza swoją sztukę, „Zaznacz wszystkie” – całe wypożyczenie klienta;
// „Zwróć zaznaczone” / „Zgłoś zgubienie…” działają na wszystkie zaznaczone.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – kary liczy Wypozyczalnia przez StrategiaCeny&.
//
// Zeskanowane tagi przychodzą z okna głównego (obsluzTag), tylko gdy ten ekran jest widoczny.

#pragma once

#include <QSet>
#include <QWidget>

#include "logika/wypozyczalnia.h"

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
    void ustawWypozyczenie(const QString& id);   // nowe wypożyczenie – czyści zaznaczenia
    QStringList zaznaczone() const;              // zaznaczone i jeszcze niezwrócone, w kolejności tabeli
    void zaznaczWszystkie();
    void zwroc();
    void zglosZgubienie();
    void przedluz();
    // Rozliczenie kilku sztuk naraz: linie poszczególnych sztuk i (gdy wszystko oddane) kaucja
    void pokazWynik(const QStringList& linie, const Wypozyczalnia::WynikZwrotu& ostatni);
    // Linia rozliczenia jednej sztuki; rodzaj: "zwrócony", "zwrócony uszkodzony", "zgubiony"
    static QString liniaSztuki(const QString& nazwa, const QString& rodzaj, const Wypozyczalnia::WynikZwrotu& wynik);

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idWypozyczenia;   // pokazywane wypożyczenie (zostaje po zamknięciu, żeby było widać rozliczenie)
    QSet<QString> m_doZwrotu;   // UID zaznaczone w kolumnie „Zwrot”
    QSet<QString> m_uszkodzone; // UID zaznaczone w kolumnie „Uszkodzony”

    QLabel* m_naglowek = nullptr;
    QLabel* m_szczegoly = nullptr;
    QTableWidget* m_tabela = nullptr;
    QPushButton* m_wszystkie = nullptr;
    QPushButton* m_zwroc = nullptr;
    QPushButton* m_zgubiony = nullptr;
    QPushButton* m_przedluz = nullptr;
    QLabel* m_wynik = nullptr;
};
