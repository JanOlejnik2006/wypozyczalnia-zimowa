// Klient wypożyczalni (dane fikcyjne – RODO). Klienci nie mają kart NFC:
// pracownik wyszukuje ich po telefonie lub nazwisku albo dodaje nowego.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Klient::Dodatki (miary do doboru sprzętu, opiekun grupy).
//
// Szkoła, firma albo grupa to też klient: imię puste, w nazwisku nazwa, a w dodatkach opiekun – jedna umowa na wszystkich.
//
// Plik klienci.txt: id;imie;nazwisko;telefon;konto;wzrost;but;din;opiekun

#pragma once

#include <QString>

class Klient {
public:
    // Klasa wewnętrzna: to, co nie jest konieczne; puste = nie podano
    struct Dodatki {
        int wzrost = 0;       // cm
        QString but;          // rozmiar, "43" albo "42.5"
        QString din;          // ustawienie wiązań z ostatniego doboru – wpisuje serwisant
        QString opiekun;      // osoba, która odpowiada za grupę; niepusty = to grupa
    };

    Klient() = default;
    Klient(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon);

    QString id() const;             // nadaje Wypozyczalnia, np. "K000001"
    QString imie() const;
    QString nazwisko() const;
    QString telefon() const;
    QString pelneNazwisko() const;  // "Jan Kowalski"
    QString konto() const;          // konto na stronie WWW (id z tabeli konta); pusty = bez konta

    const Dodatki& dodatki() const;
    bool grupa() const;
    QString opisMiar() const;       // "178 cm, but 43, DIN 6"; puste, gdy nic nie podano

    void ustawImie(const QString& imie);
    void ustawNazwisko(const QString& nazwisko);
    void ustawTelefon(const QString& telefon);
    void ustawKonto(const QString& konto);
    void ustawDodatki(const Dodatki& dodatki);

    // Kasuje dane osobowe. Zostaje samo ID, bo wskazują na nie stare wypożyczenia.
    void usunDane();
    bool usuniety() const;

    // Wyszukiwanie: czy fraza pasuje do telefonu (cyfry, bez spacji) albo nazwiska
    // (początek, bez rozróżniania wielkości liter)
    bool pasuje(const QString& fraza) const;
    // Czy to ta sama osoba: nazwisko i telefon (dziewięć ostatnich cyfr, więc „+48” nie przeszkadza)
    bool taSamaOsoba(const Klient& inny) const;

private:
    QString m_id;
    QString m_imie;
    QString m_nazwisko;
    QString m_telefon;
    QString m_konto;
    Dodatki m_dodatki;
};
