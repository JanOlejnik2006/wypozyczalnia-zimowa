// Serwer strony WWW – mały serwer HTTP na QTcpServer. Sam nie wie, co jest na stronie:
// zapytanie dostają po kolei jej części (Obsluga), aż któraś odpowie.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – SerwerWww::Polaczenie;
//   - POLIMORFIZM      – części strony woła przez Obsluga*.
//
// Szyfrowania (https) pilnuje program stojący przed serwerem, np. Caddy; jego adres jest w config.txt
// (adres_strony=https://…), a przy każdym zapytaniu dopisuje X-Forwarded-Proto. Bez niego konta działają
// tylko na komputerze, na którym działa serwer.

#pragma once

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <vector>

#include "zapytanie.h"

class QTcpServer;
class QTcpSocket;

class SerwerWww : public QObject {
    Q_OBJECT

public:
    explicit SerwerWww(const QString& adresStrony = {}, QObject* rodzic = nullptr);

    void dodaj(Obsluga& czesc);   // w tej kolejności dostają zapytania; musi istnieć dłużej niż serwer
    bool uruchom(const QHostAddress& adres, quint16 port, QString* blad = nullptr);
    quint16 port() const;

private:
    // Klasa wewnętrzna: to, co już przyszło od jednej przeglądarki
    struct Polaczenie {
        QByteArray dane;
        qsizetype poczatekTresci = -1;   // -1 = nagłówek jeszcze niecały
        qsizetype dlugoscTresci = 0;
    };

    void odbierz(QTcpSocket* gniazdo);
    void obsluz(QTcpSocket* gniazdo, const Polaczenie& polaczenie);
    bool bezpieczne(const QTcpSocket* gniazdo, const Zapytanie& zapytanie) const;
    void wyslij(QTcpSocket* gniazdo, const Odpowiedz& odpowiedz, bool zTrescia = true) const;

    bool m_https = false;
    QTcpServer* m_serwer = nullptr;
    std::vector<Obsluga*> m_czesci;
    QHash<QTcpSocket*, Polaczenie> m_polaczenia;   // tylko te, które czekają na odpowiedź
};
