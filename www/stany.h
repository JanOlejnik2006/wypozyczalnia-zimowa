// Stany magazynowe: ile sztuk danego rozmiaru jest wolnych w oddziale w wybranym terminie i ile to kosztuje.
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – Stany::Koszyk (co, gdzie i kiedy klient chce wypożyczyć), Stany::Wycena, Stany::Sztuki;
//   - DZIEDZICZENIE    – Stany : Obsluga;
//   - POLIMORFIZM      – pliki czyta przez Repozytorium&, ceny liczy przez StrategiaCeny*.
//
// Adresy:
//   GET  /api/stany?od=2026-12-27&dni=2   oddziały, wolne sztuki w tym terminie, cennik (bez parametrów: od dziś na dzień)
//   POST /api/wycena  {"oddzial","od","dni","pozycje":[{"rodzaj","rozmiar"}]}
//
// Z bazy przychodzą tylko dane sprzętu, terminy zwrotów i rezerwacje bez nazwisk; są pamiętane przez chwilę,
// więc odświeżanie strony nie obciąża bazy. Ceny, telefony i godziny otwarcia – z plików aplikacji.

#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <functional>
#include <vector>

#include "model/cennik.h"
#include "model/oddzial.h"
#include "model/rezerwacja.h"
#include "zapytanie.h"

class Baza;
class Repozytorium;

class Stany : public QObject, public Obsluga {
    Q_OBJECT

public:
    // Zasady rezerwacji – te same liczby są w regulaminie
    static constexpr int MAKS_DNI = 14;
    static constexpr int MAKS_NAPRZOD = 60;       // dni od dziś do odbioru
    static constexpr int MAKS_RZECZY = 20;        // w jednej rezerwacji – rodzina z kompletami
    static constexpr int MAKS_REZERWACJI = 3;     // aktywnych na jednym koncie

    struct Koszyk {
        QString oddzial;
        QDate od;
        int dni = 1;
        QTime godzina;            // o której klient chce odebrać; niepoprawna = nie podał
        QList<Rezerwacja::Pozycja> pozycje;

        QDate zwrot() const { return od.addDays(dni); }
        static bool zJson(const QJsonObject& dane, Koszyk& koszyk);   // false = niepoprawne dane
    };
    struct Wycena {
        QString taryfa;         // klucz i nazwa najtańszej taryfy
        QString nazwaTaryfy;
        QList<double> ceny;     // każdej pozycji, przed rabatem
        double rabat = 0.0;
        QStringList komplety;
        double cena = 0.0;      // za wszystko, po rabacie
        double kaucja = 0.0;
    };

    Stany(Baza& baza, Repozytorium& pliki, QObject* rodzic = nullptr);

    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

    bool wczytajPliki(QString* blad = nullptr);   // przy błędzie zostają poprzednie dane
    void ustawWaznosc(int ms);                    // jak długo pamiętać dane z bazy (domyślnie 15 s)

    // Woła gotowe(true), gdy dane są świeże; nowe = pobierz, nawet jeśli te sprzed chwili wystarczą
    using Gotowe = std::function<void(bool ok)>;
    void odswiez(bool nowe, const Gotowe& gotowe);

    int wolne(const QString& oddzial, const Rezerwacja::Pozycja& pozycja, const QDate& od, const QDate& doDnia) const;
    QStringList brakuje(const Koszyk& koszyk) const;     // opisy rzeczy, których w tym terminie nie ma
    QString przeszkoda(const Koszyk& koszyk) const;      // dlaczego nie można zarezerwować; pusty = można
    Wycena wycen(const Koszyk& koszyk) const;
    int aktywneRezerwacje(const QString& idKonta) const;
    QJsonObject opisOddzialu(const QString& id) const;   // nazwa, adres, telefon, położenie, godziny
    static QDate dzis();                                 // w Polsce, także gdy serwer stoi gdzie indziej

private:
    // Jeden rozmiar w jednym oddziale
    struct Sztuki {
        int wolne = 0;
        QList<QDate> wracaja;          // wypożyczone – kiedy mają wrócić (spóźnionych nie liczymy)
        QList<Rezerwacja> zajete;      // rezerwacje; dwie sztuki w jednej rezerwacji = dwa wpisy
    };
    using Klucz = QStringList;         // oddział, rodzaj, rozmiar

    void podajStany(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void podajWycene(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void pobierz();
    void przelicz(const QJsonArray& sprzet, const QJsonArray& wypozyczone, const QJsonArray& rezerwacje);
    static int wolne(const Sztuki& sztuki, const QDate& od, const QDate& doDnia);
    const Oddzial* informacje(const QString& id) const;

    Baza& m_baza;
    Repozytorium& m_pliki;
    Cennik m_cennik;
    std::vector<Oddzial> m_informacje;   // telefony, położenie i godziny z pliku
    QJsonArray m_oddzialy;               // z bazy: id, nazwa, adres
    QMap<Klucz, Sztuki> m_sztuki;
    QList<Rezerwacja> m_rezerwacje;      // nieodebrane, od dziś
    QDateTime m_pobrano;                 // nieustawione = jeszcze nic nie pobrano
    bool m_aktualne = false;             // false = ostatnie pobranie się nie udało, dane są starsze
    bool m_konta = false;                // baza ma tabele kont i rezerwacji, a klucz daje do nich dostęp
    bool m_pobieranie = false;
    int m_waznoscMs = 15000;
    QList<Gotowe> m_czekajacy;           // kilka przeglądarek naraz = jedno pobranie z bazy
};
