// Blokada logowania: po 5 złych hasłach do jednego konta każda następna próba wymaga coraz dłuższej przerwy:
// minuta, 5, 10, 30 minut, godzina, dwie, a potem tydzień. Liczy próby ze wszystkich komputerów razem.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Blokada::Konto.
//
// Zdejmuje ją dobre hasło (gdy minie przerwa) albo ustawienie nowego hasła linkiem z wiadomości. Klucz dostępu
// (passkey) działa także podczas przerwy, więc nikt obcy nie odetnie klienta od konta, wpisując złe hasła.
// Tak samo liczy adresy, na które nie ma konta – inaczej strona zdradzałaby, kto je ma.

#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>

class Blokada {
public:
    static constexpr int PROB_BEZ_PRZERWY = 5;

    // Liczy próbę i zwraca 0 albo – gdy trwa przerwa – ile sekund jeszcze czekać (próba się wtedy nie liczy).
    // Liczy się przed sprawdzeniem hasła, żeby wiele prób wysłanych naraz nie ominęło limitu.
    qint64 proba(const QString& email);
    qint64 ileCzekac(const QString& email) const;
    void oddaj(const QString& email);     // hasła nie udało się sprawdzić (awaria) – to nie wina klienta
    void zdejmij(const QString& email);
    void zapomnijStare();

    static QString opisCzasu(qint64 sekundy);   // „5 minut”, „tydzień”
    void przesunCzas(qint64 sekundy) { m_przesuniecie += sekundy; }   // tylko dla testów

private:
    // Klasa wewnętrzna: złe próby do jednego konta
    struct Konto {
        int proby = 0;
        QDateTime ostatnia;
        QDateTime przerwaDo;
    };
    QDateTime teraz() const { return QDateTime::currentDateTimeUtc().addSecs(m_przesuniecie); }

    QHash<QString, Konto> m_konta;   // adres e-mail → próby
    qint64 m_przesuniecie = 0;
};
