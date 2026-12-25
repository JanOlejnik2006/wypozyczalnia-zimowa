// Rezerwacja sprzętu ze strony WWW albo przez telefon. Klient rezerwuje rodzaj i rozmiar, a konkretną sztukę wydaje oddział.
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – Rezerwacja::Pozycja (jedna rzecz: rodzaj sprzętu i rozmiar), Rezerwacja::Dane;
//   - POLIMORFIZM      – rodzaj i rozmiar odczytuje z Sprzet&, nie wiedząc, co to za sprzęt.
//
// Rezerwacje są w bazie na serwerze (tabela rezerwacje, db/schema.sql): zakłada je strona WWW albo aplikacja, a wydaje aplikacja.
// Rezerwacja jest bezpłatna; umowę i zapłatę załatwia się w oddziale przy odbiorze.

#pragma once

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QTime>
#include <vector>

#include "model/klient.h"

class Sprzet;

enum class StatusRezerwacji {
    Nowa,          // sprzęt czeka na klienta
    Odebrana,      // wydany – dalej to zwykłe wypożyczenie
    Anulowana,     // przez klienta albo oddział
    Nieodebrana,   // klient nie przyszedł
};

QString statusRezerwacjiNaTekst(StatusRezerwacji status);   // jak w bazie: "nowa", "odebrana", …
bool statusRezerwacjiZTekstu(const QString& tekst, StatusRezerwacji& status);

class Rezerwacja {
public:
    // Klasa wewnętrzna: jedna rzecz z rezerwacji
    struct Pozycja {
        QString rodzaj;    // narty, snowboard, buty-narciarskie, buty-snowboardowe, kask, kijki
        QString rozmiar;   // "170", "43", "M"

        QString typ() const;    // typ sprzętu z cennika, np. "buty"
        QString opis() const;   // "Narty 170 cm", "Buty snowboardowe 43"
        bool pasuje(const Sprzet& sztuka) const;
        bool operator==(const Pozycja& inna) const { return rodzaj == inna.rodzaj && rozmiar == inna.rozmiar; }
    };

    // Klasa wewnętrzna: to, co wpisuje obsługa przy rezerwacji przez telefon albo zmianie terminu; cenę liczy program
    struct Dane {
        Klient klient;           // przy zmianie bez znaczenia
        QDate od;
        QDate doDnia;
        QTime godzina;           // niepoprawna = klient nie wie
        QList<Pozycja> pozycje;
    };

    // Buty narciarskie i snowboardowe to w programie jeden typ – różnią się nazwą
    static QString rodzaj(const QString& typ, const QString& nazwa);
    static Pozycja pozycjaSprzetu(const Sprzet& sztuka);
    static bool znanyRodzaj(const QString& rodzaj);

    // Wiersz tabeli rezerwacje, opcjonalnie z danymi klienta (konta(...)); false = niepełny albo błędny
    static bool zJson(const QJsonObject& wiersz, Rezerwacja& wynik);
    static QJsonArray pozycjeNaJson(const QList<Pozycja>& pozycje);
    static bool pozycjeZJson(const QJsonValue& wartosc, QList<Pozycja>& pozycje);

    QString id() const { return m_id; }                     // np. "R-100001"
    QString oddzial() const { return m_oddzial; }
    QDate dataOd() const { return m_od; }                   // dzień odbioru
    QDate dataDo() const { return m_do; }                   // dzień zwrotu
    QTime godzina() const { return m_godzina; }             // o której klient chce przyjść; niepoprawna = nie wie
    int liczbaDni() const { return int(m_od.daysTo(m_do)); }
    const QList<Pozycja>& pozycje() const { return m_pozycje; }
    QString taryfa() const { return m_taryfa; }             // klucz StrategiaCeny – najtańsza dla tego terminu
    double cena() const { return m_cena; }                  // wyliczona przy rezerwacji
    double kaucja() const { return m_kaucja; }
    StatusRezerwacji status() const { return m_status; }
    QString opisSprzetu() const;                            // "Narty 170 cm, Kask M"
    QList<Pozycja> brakujace(const std::vector<const Sprzet*>& sztuki) const;   // czego z rezerwacji nie ma wśród tych sztuk

    QString idKonta() const { return m_klient.konto(); }
    const Klient& klient() const { return m_klient; }       // dane z konta na stronie, bez ID z bazy klientów oddziału

private:
    QString m_id;
    QString m_oddzial;
    QDate m_od;
    QDate m_do;
    QTime m_godzina;
    QList<Pozycja> m_pozycje;
    QString m_taryfa;
    double m_cena = 0.0;
    double m_kaucja = 0.0;
    StatusRezerwacji m_status = StatusRezerwacji::Nowa;
    Klient m_klient;
};
