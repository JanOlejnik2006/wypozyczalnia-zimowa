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
// Złe hasła: coraz dłuższe przerwy (blokada.h). Logowanie kluczem dostępu: passkey.h.
// Wiadomości: na jeden adres najwyżej 3 linki każdego rodzaju na dobę. Link działa całą dobę, więc nawet gdy ktoś
// obcy wykorzysta ten limit, właściciel ma w skrzynce działający link.
// Sesja: losowy numer w ciastku niedostępnym dla skryptów; pamięta go tylko ten program, więc po ponownym
// uruchomieniu serwera trzeba się zalogować. Powiązanie z bazą klientów oddziału: przy wydaniu rezerwacji
// aplikacja dopisuje konto do swojego klienta i do wypożyczenia (wypozyczenia.konto).

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QThreadPool>
#include <functional>

#include "blokada.h"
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
        QDateTime wygasa;   // po takim czasie bez kliknięcia
        QDateTime koniec;   // a najpóźniej wtedy, nawet używana bez przerwy
    };

    // regulamin – jego obecna wersja; zapisuje się przy koncie jako przyjęta
    Konta(Baza& baza, Poczta& poczta, const QString& adresStrony, const QString& regulamin, QObject* rodzic = nullptr);

    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

    // Kto jest zalogowany; pusty idKonta = nikt
    Sesja zalogowany(const Zapytanie& zapytanie);
    // Najwyżej tyle razy w ciągu podanych sekund (domyślnie kwadrans); false = za dużo
    bool wolnoProbowac(const QString& klucz, int ile, int sekundy = 15 * 60);
    // Sprawdza hasło zalogowanego klienta; przy złym sama odpowiada
    void sprawdzHaslo(const QString& haslo, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz,
                      const std::function<void(const Sesja& sesja)>& dalej);
    Odpowiedz nowaSesja(const QString& idKonta, const QString& email);
    Blokada& blokada() { return m_blokada; }

    static QString skrotHasla(const QString& haslo);                       // "powtórzenia$sól$skrót"
    static bool pasujeHaslo(const QString& haslo, const QString& skrot);
    static QString bladHasla(const QString& haslo, const QString& email);  // czemu nie może być hasłem; pusty = może

private:
    // Klasa wewnętrzna: jednorazowy link z wiadomości
    struct Kod {
        QString idKonta;
        QString email;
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

    // Klasa wewnętrzna: kiedy ktoś próbował; starsze niż tyle sekund się nie liczą
    struct Proby {
        QList<QDateTime> kiedy;
        int sekundy = 0;
    };

    // Dwa limity wiadomości, o które może poprosić każdy: na jeden adres i z jednego komputera
    bool wolnoPisac(const QString& rodzaj, const QString& email, const QString& adres);
    void zakonczSesje(const QString& idKonta);   // na wszystkich urządzeniach; linki z wiadomości też przestają działać
    void wyslijLink(const QString& idKonta, const QString& email, bool noweHaslo);
    void zapomnijStare();

    // Skrót hasła liczy się celowo długo. W osobnym wątku, żeby w tym czasie strona odpowiadała innym;
    // gdy czeka już za dużo osób, od razu odpowiada, że serwer jest zajęty.
    template <typename Wynik>
    void policzWTle(const std::function<Wynik()>& licz, const Odpowiadanie& odpowiedz,
                    const std::function<void(const Wynik& wynik)>& dalej);

    Baza& m_baza;
    Poczta& m_poczta;
    QString m_adresStrony;
    QString m_regulamin;
    QHash<QByteArray, Sesja> m_sesje;   // numer z ciastka → kto
    QHash<QByteArray, Kod> m_kody;
    QHash<QString, Proby> m_proby;
    Blokada m_blokada;
    int m_wKolejce = 0;
    QThreadPool m_watki;   // na końcu: przy zamykaniu programu czeka na liczone skróty
};
