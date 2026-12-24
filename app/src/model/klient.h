// Klient wypożyczalni (dane fikcyjne – RODO). Klienci nie mają kart NFC:
// pracownik wyszukuje ich po telefonie lub nazwisku albo dodaje nowego.
//
// Wymagania prowadzącego: – (zwykła klasa modelu danych)
//
// Plik klienci.txt: id;imie;nazwisko;telefon;konto

#pragma once

#include <QString>

class Klient {
public:
    Klient() = default;
    Klient(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon);

    QString id() const;             // nadaje Wypozyczalnia, np. "K000001"
    QString imie() const;
    QString nazwisko() const;
    QString telefon() const;
    QString pelneNazwisko() const;  // "Jan Kowalski"
    QString konto() const;          // konto na stronie WWW (id z tabeli konta); pusty = bez konta

    void ustawImie(const QString& imie);
    void ustawNazwisko(const QString& nazwisko);
    void ustawTelefon(const QString& telefon);
    void ustawKonto(const QString& konto);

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
};
