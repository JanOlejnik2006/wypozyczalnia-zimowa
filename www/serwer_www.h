// Serwer strony WWW – mały serwer HTTP na QTcpServer. Sam nie wie, co jest na stronie:
// zapytanie dostają po kolei jej części (Obsluga), aż któraś odpowie.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – SerwerWww::Polaczenie;
//   - POLIMORFIZM      – części strony woła przez Obsluga*.
//
// Szyfrowania (https) pilnuje program stojący przed serwerem, np. Caddy; jego adres jest w config.txt
// (adres_strony=https://…), a przy każdym zapytaniu dopisuje X-Forwarded-Proto. Bez niego konta działają
// tylko na komputerze, na którym działa serwer. Program od https musi działać na tym samym komputerze:
// nagłówki X-Forwarded-… od kogokolwiek innego są pomijane, bo każdy może je sobie dopisać.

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
    static constexpr int ZAPYTAN_NA_MINUTE = 600;   // z jednego adresu; zwykłe wejście na stronę to kilkanaście

    explicit SerwerWww(const QString& adresStrony = {}, QObject* rodzic = nullptr);

    // Strona publiczna bez skrzynki pocztowej: nie ma jak sprawdzić, czyj jest adres e-mail, więc nie ma też kont
    void wylaczKonta();
    void ustawLimitPolaczen(int ile);   // naraz, ze wszystkich adresów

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
    bool zaPosrednikiem(const QTcpSocket* gniazdo) const;   // zapytanie przekazał program od https
    bool bezpieczne(const QTcpSocket* gniazdo, const Zapytanie& zapytanie) const;
    bool wLimicie(const QTcpSocket* gniazdo, const QString& adres);
    void wyslij(QTcpSocket* gniazdo, const Odpowiedz& odpowiedz, bool zTrescia = true) const;

    QString m_domena;        // z adresu strony
    bool m_https = false;
    bool m_konta = true;
    int m_otwarte = 0;
    int m_maksPolaczen = 500;
    QHash<QString, int> m_ruch;   // adres → ile zapytań w tej minucie
    QTcpServer* m_serwer = nullptr;
    std::vector<Obsluga*> m_czesci;
    QHash<QTcpSocket*, Polaczenie> m_polaczenia;   // tylko te, które czekają na odpowiedź
};
