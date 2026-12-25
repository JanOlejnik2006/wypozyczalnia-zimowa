// Zaplecze – to, co obsługa zapisuje dla siebie: sprzęt odłożony do rezerwacji, usterki i przeglądy, zamknięcia dnia,
// notatka dla następnej zmiany, lista pracowników. Zostaje na tym komputerze, na serwer nic z tego nie idzie.
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – Zaplecze::WpisSerwisu, Zaplecze::Kasa, Zaplecze::Notatka;
//   - POLIMORFIZM      – zapisuje przez Repozytorium&, więc w czasie pokazu nic nie trafia do plików.
//
// Dostęp: wypozyczalnia.zaplecze(). Metody zmieniające dane jak w Wypozyczalnia: false = nic nie zmieniono, opis w blad.

#pragma once

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <vector>

#include "model/oddzial.h"
#include "model/pracownik.h"

class Repozytorium;
class Wypozyczalnia;

class Zaplecze {
public:
    // Klasa wewnętrzna: wpis w książce serwisowej
    struct WpisSerwisu {
        QDate data;
        QString uid;
        QString rodzaj;      // "usterka", "naprawa", "przeglad"
        QString opis;
        QString pracownik;
    };

    // Klasa wewnętrzna: rozliczenie kasy na koniec dnia
    struct Kasa {
        QDateTime czas;
        double naStart = 0.0;    // gotówka zostawiona w kasie rano
        double gotowka = 0.0;    // przyjęta minus oddana od poprzedniego zamknięcia
        double karta = 0.0;
        double jest = 0.0;       // policzone w kasie
        QString pracownik;

        double powinno() const { return naStart + gotowka; }
        double roznica() const { return jest - powinno(); }
    };

    // Klasa wewnętrzna: notatka dla następnej zmiany
    struct Notatka {
        QDateTime czas;
        QString pracownik;
        QString tekst;
    };

    Zaplecze(const Wypozyczalnia& wypozyczalnia, Repozytorium& repozytorium);

    bool wczytaj(QString* blad = nullptr);

    // --- Sprzęt odłożony do rezerwacji ---
    bool odloz(const QString& uid, const QString& idRezerwacji, QString* blad = nullptr);
    bool zdejmij(const QStringList& uidy, QString* blad = nullptr);
    // Rezerwacja, dla której sztuka czeka; pusty = nie jest odłożona albo ta rezerwacja już nie czeka na odbiór
    QString dlaKogo(const QString& uid) const;
    QStringList odlozone(const QString& idRezerwacji) const;   // UID

    // --- Serwis ---
    bool dodajWpis(const QString& uid, const QString& rodzaj, const QString& opis, QString* blad = nullptr);
    std::vector<WpisSerwisu> wpisy(const QString& uid) const;   // od najnowszego
    QString usterka(const QString& uid) const;                  // opis ostatniej, jeszcze nienaprawionej
    // Narty i snowboardy, którym należy się ostrzenie i smarowanie: UID → ile wypożyczeń od ostatniego przeglądu
    QMap<QString, int> doPrzegladu() const;

    // --- Kasa ---
    Kasa doZamkniecia() const;   // wpłaty od poprzedniego zamknięcia; naStart jak poprzednio
    bool zamknijDzien(double naStart, double jest, QString* blad = nullptr);
    const std::vector<Kasa>& zamkniecia() const;

    // --- Notatka ---
    const Notatka& notatka() const;   // tekst może mieć kilka linii; pusty = nie ma notatki
    bool ustawNotatke(const QString& tekst, QString* blad = nullptr);

    // --- Pracownicy ---
    const std::vector<Pracownik>& pracownicy() const;
    // Dodawanie, usuwanie i zmiany – tylko zalogowany kierownik. Musi zostać choć jeden kierownik, a każdy kierownik ma mieć PIN.
    // Gdy jest administrator, konta kierowników i administratorów zmienia tylko on i ostatniego nie da się usunąć.
    bool zmienPracownikow(const std::vector<Pracownik>& nowi, QString* blad = nullptr);
    // Czy zalogowana osoba może zmieniać cennik, pracowników i widzieć kod zapasowy
    bool kierownik() const;
    // Nadawanie ról i przywracanie kopii: administrator, a dopóki go nie ma – kierownik
    bool pelneUprawnienia() const;
    // Pierwszy kierownik albo administrator, gdy na liście nie ma żadnego: nowa osoba albo ktoś z listy (ten sam login)
    bool ustawKierownika(const Pracownik& osoba, QString* blad = nullptr);
    // Własny PIN: trzeba znać dotychczasowy, chyba że konto jeszcze go nie ma
    bool ustawPin(const QString& login, const QString& dotychczasowy, const QString& nowy, QString* blad = nullptr);
    bool jestKierownik() const;   // na liście; stary plik bez ról nie ma żadnego – wtedy ustawia go okno przy starcie
    // --- Informacje o tym oddziale dla klientów (oddzialy.txt): telefon, miejsce na mapie, godziny ---
    Oddzial oddzial() const;   // bez wpisu w pliku – sam identyfikator
    bool zmienOddzial(const Oddzial& oddzial, QString* blad = nullptr);
    QString nazwaPracownika(const QString& login) const;   // "Anna Zawadzka", a nieznanego – sam login

private:
    bool zapiszPracownikow(const std::vector<Pracownik>& nowi, QString* blad);
    bool zapiszOdlozone(const QMap<QString, QString>& nowe, QString* blad);

    const Wypozyczalnia& m_wypozyczalnia;
    Repozytorium& m_repozytorium;
    QMap<QString, QString> m_odlozone;   // UID → rezerwacja
    std::vector<WpisSerwisu> m_serwis;
    std::vector<Kasa> m_zamkniecia;
    Notatka m_notatka;
    std::vector<Pracownik> m_pracownicy;
};
