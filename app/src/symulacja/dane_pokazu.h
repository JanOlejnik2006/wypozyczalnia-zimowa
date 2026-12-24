// Dane do pokazu: wymyślony duży magazyn, klienci i wypożyczenia z ostatnich tygodni. Dochodzą do prawdziwych danych
// oddziału, ale tylko w pamięci (RepozytoriumPokazu).
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – DanePokazu::Sztuka, DanePokazu::Osoba, DanePokazu::Okres;
//   - POLIMORFIZM      – sprzęt powstaje przez Sprzet::utworz(), ceny i kary liczy StrategiaCeny&.
//
// Historia powstaje dzień po dniu: najpierw zwroty, potem nowe wypożyczenia, aż u klientów jest ZAJETE sprzętu.
// Dzięki temu żadna sztuka nie jest naraz u dwóch osób, część ma wrócić dzisiaj, a kilka jest po terminie.

#pragma once

#include <QDate>
#include <QHash>
#include <QMap>
#include <QRandomGenerator>
#include <QSet>
#include <QStringList>
#include <memory>
#include <vector>

#include "model/klient.h"
#include "model/sprzet.h"
#include "model/wypozyczenie.h"

class Wypozyczalnia;

class DanePokazu {
public:
    // Do kogo pasuje sztuka – narciarz nie dostanie butów snowboardowych, a dziecko dużego kasku
    enum class Grupa {
        Narty, Deska, ButyNarciarskie, ButySnowboardowe, Kask, Kijki,
        NartyDzieci, ButyDzieci, KaskDzieci, KijkiDzieci,
    };

    // Klasa wewnętrzna: wymyślona sztuka sprzętu
    struct Sztuka {
        Grupa grupa = Grupa::Narty;
        int rozmiar = 0;   // cm albo numer buta; kask: XS = 0, S = 1, M = 2, L = 3, XL = 4
    };
    // Klasa wewnętrzna: wymyślony klient
    struct Osoba {
        QString imie;
        QString nazwisko;
        QString telefon;
    };
    // Klasa wewnętrzna: na ile i w jakiej taryfie ktoś bierze sprzęt
    struct Okres {
        QString taryfa;
        int ile = 1;       // dni, a w taryfie godzinowej godziny
    };
    using Wolne = QMap<Grupa, QStringList>;   // grupa → UID wolnych sztuk

    static constexpr double ZAJETE = 0.55;    // taka część sprzętu jest u klientów

    // wypozyczalnia – prawdziwe dane: numery i UID pokazu nie mogą się z nimi powtórzyć;
    // pracownicy – loginy, które trafią do historii; ziarno – to samo ziarno daje te same dane
    DanePokazu(const Wypozyczalnia& wypozyczalnia, const QStringList& pracownicy, quint32 ziarno);

    const std::vector<std::unique_ptr<Sprzet>>& sprzet() const;
    const std::vector<Klient>& klienci() const;
    const std::vector<Wypozyczenie>& wypozyczenia() const;   // od najstarszego

    // Czy to wymyślił pokaz: UID sztuki, ID klienta albo wypożyczenia. Resztą symulacja nie może ruszać.
    bool nalezy(const QString& id) const;
    void dopisz(const QString& id);   // klient albo wypożyczenie, które symulacja dodała w trakcie

    // --- Losowanie, wspólne dla historii i ruchu na żywo ---
    QRandomGenerator& los();
    Osoba osoba();
    Okres okres(const Wypozyczalnia& wypozyczalnia, const QDate& od);
    // Sprzęt dla jednego klienta: jednej osoby albo rodziny. Każdy dostaje pasujący zestaw w swoim rozmiarze,
    // a wydane sztuki znikają z wolnych. Pusta lista = nie ma już nart ani desek.
    QStringList dobierz(Wolne& wolne);

    // Teraz w wypożyczalni – tylko sprzęt pokazu
    Wolne wolne(const Wypozyczalnia& wypozyczalnia) const;
    double zajete(const Wypozyczalnia& wypozyczalnia) const;   // jaka część sprawnego sprzętu jest u klientów

private:
    void wymyslSprzet(const Wypozyczalnia& wypozyczalnia);
    void wymyslWypozyczenia(const Wypozyczalnia& wypozyczalnia, const QStringList& pracownicy);
    QString wezNajblizszy(Wolne& wolne, Grupa grupa, int wzrost) const;

    QRandomGenerator m_los;
    std::vector<std::unique_ptr<Sprzet>> m_sprzet;
    std::vector<Klient> m_klienci;
    std::vector<Wypozyczenie> m_wypozyczenia;
    QHash<QString, Sztuka> m_sztuki;   // UID → co to za sztuka
    QSet<QString> m_dopisane;          // ID klientów i wypożyczeń
};
