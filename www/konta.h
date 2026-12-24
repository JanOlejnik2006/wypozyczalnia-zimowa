// Konta klientów: zakładanie, logowanie, zmiana danych i hasła, pobranie i usunięcie swoich danych.
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – Konta::Sesja (zalogowana przeglądarka), Konta::Kod (link z wiadomości);
//   - DZIEDZICZENIE    – Konta : Obsluga;
//   - POLIMORFIZM      – wiadomości wysyła przez Poczta&.
//
// Adresy (wszystkie pod /api/konto; konta działają tylko przez https albo na tym samym komputerze):
//   GET  /api/konto               {"konto":{…}} z rezerwacjami i wypożyczeniami albo {"konto":null}
//   GET  /api/konto/moje-dane     to samo jako plik do pobrania
//   POST /api/konto/zaloz, potwierdz, zaloguj, wyloguj, zmien, zmien-haslo, przypomnij, ustaw-haslo, usun
//
// Hasła: PBKDF2-HMAC-SHA512, 220 000 powtórzeń (zalecenie OWASP), osobna sól dla każdego konta.
// Sesja: losowy numer w ciastku niedostępnym dla skryptów; pamięta go tylko ten program, więc po ponownym
// uruchomieniu serwera trzeba się zalogować. Powiązanie z bazą klientów oddziału: przy wydaniu rezerwacji
// aplikacja dopisuje konto do swojego klienta i do wypożyczenia (wypozyczenia.konto).

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <functional>

#include "zapytanie.h"

class Baza;
class Poczta;

class Konta : public QObject, public Obsluga {
    Q_OBJECT

public:
    // Klasa wewnętrzna: jedna zalogowana przeglądarka
    struct Sesja {
        QString idKonta;
        QString email;
        QDateTime wygasa;
    };

    // regulamin – jego obecna wersja; zapisuje się przy koncie jako przyjęta
    Konta(Baza& baza, Poczta& poczta, const QString& adresStrony, const QString& regulamin, QObject* rodzic = nullptr);

    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

    // Kto jest zalogowany; pusty idKonta = nikt
    Sesja zalogowany(const Zapytanie& zapytanie);
    // Limit prób (np. haseł) w ciągu kwadransa; false = za dużo
    bool wolnoProbowac(const QString& klucz, int ile);

    static QString skrotHasla(const QString& haslo);                       // "powtórzenia$sól$skrót"
    static bool pasujeHaslo(const QString& haslo, const QString& skrot);

private:
    // Klasa wewnętrzna: jednorazowy link z wiadomości
    struct Kod {
        QString idKonta;
        bool noweHaslo = false;   // false = potwierdzenie adresu
        QDateTime wygasa;
    };
    using Obsluzenie = void (Konta::*)(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);

    void podaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz, bool plik);
    void zaloz(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void potwierdz(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void zaloguj(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void wyloguj(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void zmien(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void zmienHaslo(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void przypomnij(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void ustawHaslo(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void usun(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);

    // Sprawdza hasło zalogowanego klienta; przy złym sama odpowiada
    void sprawdzHaslo(const QString& haslo, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz,
                      const std::function<void(const Sesja& sesja)>& dalej);
    Odpowiedz nowaSesja(const QString& idKonta, const QString& email, bool https);
    void zakonczSesje(const QString& idKonta);   // na wszystkich urządzeniach; linki z wiadomości też przestają działać
    void wyslijLink(const QString& idKonta, const QString& email, bool noweHaslo);
    void zapomnijStare();

    Baza& m_baza;
    Poczta& m_poczta;
    QString m_adresStrony;
    QString m_regulamin;
    QHash<QByteArray, Sesja> m_sesje;   // numer z ciastka → kto
    QHash<QByteArray, Kod> m_kody;
    QHash<QString, QList<QDateTime>> m_proby;
};
