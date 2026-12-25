// Ekran Zwrot: skan sprzętu → jego wypożyczenie i pozycje, zwrot (z uszkodzeniem albo bez),
// zgłoszenie zgubienia, przedłużenie, rozliczenie kar z kaucją.
//
// Kilka sztuk naraz: każda niezwrócona sztuka ma w tabeli pole „Zwrot” (i „Uszkodzony” z kwotą opłaty).
// Skan zaznacza swoją sztukę, „Zaznacz wszystkie” – całe wypożyczenie klienta;
// „Zwróć zaznaczone” / „Zgłoś zgubienie…” działają na wszystkie zaznaczone.
// Bez skanu (klient dzwoni albo wszystko zgubił) wypożyczenie otwiera się z pola na górze.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – kary liczy Wypozyczalnia przez StrategiaCeny&.
//
// Zeskanowane tagi przychodzą z okna głównego (obsluzTag), tylko gdy ten ekran jest widoczny.

#pragma once

#include <QMap>
#include <QSet>
#include <QWidget>

#include "logika/wypozyczalnia.h"

class PasekPlatnosci;
class QLabel;
class QLineEdit;
class QPushButton;
class QStandardItemModel;
class QTableWidget;
class ObceWypozyczenie;
class SiecOddzialow;

class EkranZwrot : public QWidget {
    Q_OBJECT

public:
    explicit EkranZwrot(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    // Zeskanowany tag: pokazuje wypożyczenie tej sztuki i zaznacza ją do zwrotu.
    // Sztuka niewypożyczona u nas – sprawdzenie na serwerze, czy nie pochodzi z innego oddziału.
    void obsluzTag(const QString& uid);

    // Dane innych oddziałów; bez tego (nullptr) przyjmuje tylko własne wypożyczenia
    void ustawSiec(SiecOddzialow* siec);

    void otworz(const QString& id);   // wypożyczenie bez skanowania: z pola na górze albo z innego ekranu
    bool pusty() const;               // żadne wypożyczenie nie jest otwarte

    void odswiez();
    void wyczysc();

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void szukajWInnychOddzialach(const QString& uid, const QString& gdyBrak);
    void zwrocObce(ObceWypozyczenie& obce, const QString& uid);
    void ustawWypozyczenie(const QString& id);   // nowe wypożyczenie – czyści zaznaczenia
    void szukajBezSkanu(const QString& fraza);   // podpowiedzi pod polem
    QStringList zaznaczone() const;              // zaznaczone i jeszcze niezwrócone, w kolejności tabeli
    void zaznaczWszystkie();
    void oznaczUszkodzony(const QString& uid);   // pyta o opłatę
    void zwroc();
    void zwrocWszystko();        // jeden przycisk, gdy wszystko wróciło całe i w terminie
    void seriaZwrotow();         // sprzęt wielu klientów naraz
    void przedluzKilka();
    void cofnij();
    void zapiszRozliczenie(const Wypozyczalnia::WynikZwrotu& ostatni);   // płatność, gdy wypożyczenie się zamknęło
    void zglosZgubienie();
    void obnizKare();            // za spóźnienie nie z winy klienta
    void wymien();               // jedna sztuka na inną tego samego rodzaju
    void przedluz();
    void pokazDokument();        // umowa albo rozliczenie w PDF
    // Kara za sztukę, gdyby wróciła teraz – z uwzględnieniem uszkodzenia i obniżki
    Wypozyczalnia::WynikZwrotu koszt(const QString& uid) const;
    double zaSpoznienie(const QString& uid) const;
    // Rozliczenie kilku sztuk naraz: linie poszczególnych sztuk i (gdy wszystko oddane) kaucja
    void pokazWynik(const QStringList& linie, const Wypozyczalnia::WynikZwrotu& ostatni, const Wypozyczenie* w);
    // Linia rozliczenia jednej sztuki; rodzaj: "zwrócony", "zwrócony uszkodzony", "zgubiony"
    static QString liniaSztuki(const QString& nazwa, const QString& rodzaj, const Wypozyczalnia::WynikZwrotu& wynik);

    Wypozyczalnia& m_wypozyczalnia;
    SiecOddzialow* m_siec = nullptr;
    bool m_szukanie = false;    // trwa zapytanie do serwera albo jest otwarte okno zwrotu z innego oddziału
    QString m_idWypozyczenia;   // pokazywane wypożyczenie (zostaje po zamknięciu, żeby było widać rozliczenie)
    QSet<QString> m_doZwrotu;   // UID zaznaczone w kolumnie „Zwrot”
    QMap<QString, double> m_uszkodzone;   // UID zaznaczone w kolumnie „Uszkodzony” → opłata
    QMap<QString, QString> m_usterki;     // UID → co się zepsuło
    QMap<QString, double> m_obnizone;     // UID → kara za spóźnienie niższa niż w cenniku
    QString m_powod;                      // dlaczego niższa

    QLineEdit* m_szukaj = nullptr;
    QStandardItemModel* m_znalezione = nullptr;
    QLabel* m_naglowek = nullptr;
    QLabel* m_szczegoly = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_brakuje = nullptr;     // duży napis: czego klient jeszcze nie oddał
    QPushButton* m_calosc = nullptr;
    QPushButton* m_cofnij = nullptr;
    PasekPlatnosci* m_platnosc = nullptr;
    QPushButton* m_wszystkie = nullptr;
    QPushButton* m_zwroc = nullptr;
    QPushButton* m_zgubiony = nullptr;
    QPushButton* m_wymien = nullptr;
    QPushButton* m_obniz = nullptr;
    QPushButton* m_przedluz = nullptr;
    QPushButton* m_dokument = nullptr;
    QLabel* m_zapowiedz = nullptr;   // ile klient zapłaci albo dostanie, zanim zwrot się zapisze
    QLabel* m_wynik = nullptr;
};
