// Co może się zdarzyć w czasie pokazu: ktoś wypożycza, ktoś oddaje, ktoś przedłuża, sprzęt wraca z naprawy.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – ZdarzenieRuchu (waga() i wykonaj() czysto wirtualne);
//   - DZIEDZICZENIE      – NoweWypozyczenie, ZwrotSprzetu, PrzedluzenieWypozyczenia, NaprawaSprzetu;
//   - POLIMORFIZM        – SymulacjaRuchu losuje zdarzenie i woła wykonaj(), nie wiedząc, które to;
//   - KLASA WEWNĘTRZNA   – ZdarzenieRuchu::Wpis (co się stało – linia na liście w panelu).
//
// Zdarzenia wołają te same metody Wypozyczalni co ekrany, więc ceny, kary i stany liczą się jak przy ladzie.
// Ruszają tylko to, co wymyślił pokaz: prawdziwy sprzęt i wypożyczenia zrobione ręcznie zostają w spokoju.

#pragma once

#include <QString>
#include <QTime>

class DanePokazu;
class Wypozyczalnia;

class ZdarzenieRuchu {
public:
    // Klasa wewnętrzna: opis tego, co się stało
    struct Wpis {
        enum class Rodzaj { Wypozyczenie, Zwrot, Oplata, Inne };   // Oplata = zwrot po terminie albo z uszkodzeniem
        Rodzaj rodzaj = Rodzaj::Inne;
        QTime czas;
        QString tytul;    // np. "Wypożyczenie, 4 szt."
        QString opis;     // np. "Anna Nowak, 2 dni, 195.50 zł"
        QString sprzet;   // np. "Narty carving 170, Buty narciarskie 42"
    };

    ZdarzenieRuchu(Wypozyczalnia& wypozyczalnia, DanePokazu& dane);
    virtual ~ZdarzenieRuchu() = default;

    // Jak często ma się zdarzać, gdy klienci mają u siebie taką część sprzętu (0–1)
    virtual int waga(double zajete) const = 0;

    // false = teraz nie ma na czym, np. nikt nie ma czego oddać
    virtual bool wykonaj(Wpis& wpis) = 0;

protected:
    QString nazwaKlienta(const QString& idKlienta) const;

    Wypozyczalnia& m_wypozyczalnia;
    DanePokazu& m_dane;
};

// Nowy albo stały klient bierze pasujące zestawy na kilka godzin, dni albo na tydzień
class NoweWypozyczenie : public ZdarzenieRuchu {
public:
    using ZdarzenieRuchu::ZdarzenieRuchu;
    int waga(double zajete) const override;
    bool wykonaj(Wpis& wpis) override;

private:
    QString klient();   // ID; pusty = nie udało się dodać
};

// Najczęściej oddaje ktoś, komu termin mija dzisiaj, czasem spóźniony, czasem przed czasem.
// Bywa, że tylko część sprzętu albo coś uszkodzonego.
class ZwrotSprzetu : public ZdarzenieRuchu {
public:
    using ZdarzenieRuchu::ZdarzenieRuchu;
    int waga(double zajete) const override;
    bool wykonaj(Wpis& wpis) override;

private:
    QString ktoOddaje();   // numer wypożyczenia; pusty = nikt
};

class PrzedluzenieWypozyczenia : public ZdarzenieRuchu {
public:
    using ZdarzenieRuchu::ZdarzenieRuchu;
    int waga(double zajete) const override;
    bool wykonaj(Wpis& wpis) override;
};

// Uszkodzona sztuka trafia do serwisu, a naprawiona wraca na półkę
class NaprawaSprzetu : public ZdarzenieRuchu {
public:
    using ZdarzenieRuchu::ZdarzenieRuchu;
    int waga(double zajete) const override;
    bool wykonaj(Wpis& wpis) override;
};
