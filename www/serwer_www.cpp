#include "serwer_www.h"

#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>

namespace {

constexpr qsizetype LIMIT_NAGLOWKA = 8 * 1024;    // bajtów
constexpr qsizetype LIMIT_TRESCI = 16 * 1024;
constexpr int LIMIT_POLACZENIA_MS = 30000;        // przeglądarka, która się nie odzywa, nie trzyma połączenia

QByteArray opisKodu(int kod)
{
    switch (kod) {
    case 200: return "OK";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Content Too Large";
    case 429: return "Too Many Requests";
    case 431: return "Request Header Fields Too Large";
    case 502: return "Bad Gateway";
    default:  return "Service Unavailable";
    }
}

// Adres do limitów. Przy IPv6 jeden dom dostaje całą pulę 2^64 adresów, więc liczy się tylko jej początek.
QString adresDoLimitow(const QHostAddress& adres)
{
    bool ipv4 = false;
    const quint32 liczba = adres.toIPv4Address(&ipv4);   // także zapisany jako ::ffff:1.2.3.4
    if (ipv4) return QHostAddress(liczba).toString();
    Q_IPV6ADDR bajty = adres.toIPv6Address();
    for (int i = 8; i < 16; ++i) bajty[i] = 0;
    return QHostAddress(bajty).toString();
}

}  // namespace

SerwerWww::SerwerWww(const QString& adresStrony, QObject* rodzic)
    : QObject(rodzic)
    , m_domena(QUrl(adresStrony).host())
    , m_https(adresStrony.startsWith("https://"))
    , m_serwer(new QTcpServer(this))
{
    connect(m_serwer, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* gniazdo = m_serwer->nextPendingConnection()) {
            if (m_otwarte >= m_maksPolaczen) {
                gniazdo->abort();
                gniazdo->deleteLater();
                continue;
            }
            ++m_otwarte;
            connect(gniazdo, &QTcpSocket::disconnected, gniazdo, &QObject::deleteLater);
            connect(gniazdo, &QObject::destroyed, this, [this, gniazdo] {
                m_polaczenia.remove(gniazdo);
                --m_otwarte;
            });
            connect(gniazdo, &QTcpSocket::readyRead, this, [this, gniazdo] { odbierz(gniazdo); });
            QTimer::singleShot(LIMIT_POLACZENIA_MS, gniazdo, &QTcpSocket::abort);
            m_polaczenia.insert(gniazdo, {});
        }
    });
    auto* minuta = new QTimer(this);
    connect(minuta, &QTimer::timeout, this, [this] { m_ruch.clear(); });
    minuta->start(60'000);
}

void SerwerWww::wylaczKonta()
{
    m_konta = false;
}

void SerwerWww::dodaj(Obsluga& czesc)
{
    m_czesci.push_back(&czesc);
}

void SerwerWww::ustawLimitPolaczen(int ile)
{
    m_maksPolaczen = ile;
}

bool SerwerWww::uruchom(const QHostAddress& adres, quint16 port, QString* blad)
{
    if (m_serwer->listen(adres, port)) {
        return true;
    }
    if (blad) *blad = m_serwer->errorString();
    return false;
}

quint16 SerwerWww::port() const
{
    return m_serwer->serverPort();
}

// ------------------------------------------------------------------ odbieranie

void SerwerWww::odbierz(QTcpSocket* gniazdo)
{
    if (!m_polaczenia.contains(gniazdo)) {
        gniazdo->readAll();   // zapytanie już obsłużone, reszta nas nie interesuje
        return;
    }
    Polaczenie& p = m_polaczenia[gniazdo];
    p.dane += gniazdo->read(LIMIT_NAGLOWKA + 4 + LIMIT_TRESCI - p.dane.size());

    if (p.poczatekTresci < 0) {
        const qsizetype koniec = p.dane.indexOf("\r\n\r\n");
        if (koniec < 0 && p.dane.size() <= LIMIT_NAGLOWKA) {
            return;   // jeszcze nie cały nagłówek
        }
        if (koniec < 0 || koniec > LIMIT_NAGLOWKA) {
            m_polaczenia.remove(gniazdo);
            wyslij(gniazdo, Odpowiedz::blad(431, "za długie zapytanie"));
            return;
        }
        p.poczatekTresci = koniec + 4;
        const QByteArray naglowek = p.dane.left(koniec).toLower();
        const qsizetype dlugosc = naglowek.indexOf("\r\ncontent-length:");
        if (dlugosc >= 0) {
            const qsizetype od = dlugosc + 17;
            const qsizetype konczy = naglowek.indexOf("\r\n", od);
            p.dlugoscTresci = naglowek.mid(od, konczy < 0 ? -1 : konczy - od).trimmed().toUInt();
        }
        if (p.dlugoscTresci > LIMIT_TRESCI) {
            m_polaczenia.remove(gniazdo);
            wyslij(gniazdo, Odpowiedz::blad(413, "za dużo danych"));
            return;
        }
    }
    if (p.dane.size() - p.poczatekTresci < p.dlugoscTresci) {
        return;   // treść jeszcze idzie
    }
    obsluz(gniazdo, m_polaczenia.take(gniazdo));
}

bool SerwerWww::zaPosrednikiem(const QTcpSocket* gniazdo) const
{
    return m_https && gniazdo->peerAddress().isLoopback();
}

bool SerwerWww::wLimicie(const QTcpSocket* gniazdo, const QString& adres)
{
    // Bez limitu tylko ktoś przy tym samym komputerze
    return (gniazdo->peerAddress().isLoopback() && QHostAddress(adres).isLoopback()) || ++m_ruch[adres] <= ZAPYTAN_NA_MINUTE;
}

bool SerwerWww::bezpieczne(const QTcpSocket* gniazdo, const Zapytanie& zapytanie) const
{
    const QString nazwa = QUrl("http://" + QString::fromLatin1(zapytanie.naglowki.value("host"))).host();
    if (zaPosrednikiem(gniazdo) && (zapytanie.naglowki.contains("x-forwarded-proto") || zapytanie.naglowki.contains("x-forwarded-for"))) {
        return m_konta && nazwa == m_domena && zapytanie.naglowki.value("x-forwarded-proto") == "https";
    }
    return gniazdo->peerAddress().isLoopback() && (nazwa == "localhost" || QHostAddress(nazwa).isLoopback());
}

void SerwerWww::obsluz(QTcpSocket* gniazdo, const Polaczenie& polaczenie)
{
    const QList<QByteArray> linie = polaczenie.dane.left(polaczenie.poczatekTresci - 4).split('\n');
    const QList<QByteArray> pierwsza = linie.first().trimmed().split(' ');
    if (pierwsza.size() != 3 || !pierwsza[2].startsWith("HTTP/1.")) {
        wyslij(gniazdo, Odpowiedz::blad(400, "niepoprawne zapytanie"));
        return;
    }
    Zapytanie z;
    const bool head = pierwsza[0] == "HEAD";
    z.metoda = head ? "GET" : pierwsza[0];
    z.sciezka = pierwsza[1].split('?').first();
    z.parametry = QUrlQuery(QString::fromLatin1(pierwsza[1].mid(z.sciezka.size() + 1)));
    for (const QByteArray& linia : linie.mid(1)) {
        const qsizetype dwukropek = linia.indexOf(':');
        if (dwukropek > 0) z.naglowki.insert(linia.left(dwukropek).trimmed().toLower(), linia.mid(dwukropek + 1).trimmed());
    }
    z.tresc = polaczenie.dane.mid(polaczenie.poczatekTresci, polaczenie.dlugoscTresci);
    z.bezpieczne = bezpieczne(gniazdo, z);
    // Za programem od https wszystkie połączenia są z tego komputera – klienta dopisuje on na końcu nagłówka
    const QByteArray przekazane = z.naglowki.value("x-forwarded-for").split(',').last().trimmed();
    const bool obcy = zaPosrednikiem(gniazdo) && !przekazane.isEmpty();
    z.adres = adresDoLimitow(obcy ? QHostAddress(QString::fromLatin1(przekazane)) : gniazdo->peerAddress());
    if (!wLimicie(gniazdo, z.adres)) {
        wyslij(gniazdo, Odpowiedz::blad(429, "Za dużo zapytań. Spróbuj ponownie za minutę."));
        return;
    }

    if (z.metoda != "GET" && z.metoda != "POST") {
        wyslij(gniazdo, Odpowiedz::blad(405, "tylko GET i POST"));
        return;
    }
    // Dane przyjmujemy tylko z naszej strony: inna nie może wysłać tu JSON-a w imieniu zalogowanego klienta
    const QByteArray zrodlo = z.naglowki.value("origin");
    if (z.metoda == "POST" && (!z.naglowki.value("content-type").startsWith("application/json")
                               || (!zrodlo.isEmpty() && zrodlo.mid(zrodlo.indexOf("://") + 3) != z.naglowki.value("host")))) {
        wyslij(gniazdo, Odpowiedz::blad(403, "zapytanie spoza strony"));
        return;
    }

    const QPointer<QTcpSocket> cel = gniazdo;   // klient może się rozłączyć, zanim przyjdzie odpowiedź z bazy
    const Odpowiadanie odpowiedz = [this, cel, head](const Odpowiedz& o) {
        if (cel) wyslij(cel, o, !head);
    };
    for (Obsluga* czesc : m_czesci) {
        if (czesc->obsluz(z, odpowiedz)) return;
    }
    odpowiedz(Odpowiedz::blad(404, "nie ma takiego adresu"));
}

// ------------------------------------------------------------------ wysyłanie

void SerwerWww::wyslij(QTcpSocket* gniazdo, const Odpowiedz& odpowiedz, bool zTrescia) const
{
    QByteArray dane = "HTTP/1.1 " + QByteArray::number(odpowiedz.kod) + ' ' + opisKodu(odpowiedz.kod) + "\r\n"
                      + "Content-Type: " + odpowiedz.typ + "\r\n"
                      + "Content-Length: " + QByteArray::number(odpowiedz.tresc.size()) + "\r\n"
                      // Strona korzysta tylko z własnych plików; nikt nie osadzi jej u siebie w ramce
                      + "Content-Security-Policy: default-src 'self'; img-src 'self' data:; frame-ancestors 'none'; "
                        "base-uri 'none'; form-action 'self'\r\n"
                      + "X-Content-Type-Options: nosniff\r\n"
                      + "Referrer-Policy: same-origin\r\n"
                      + "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\n"
                      + "Cross-Origin-Opener-Policy: same-origin\r\n"
                      + "Cross-Origin-Resource-Policy: same-origin\r\n"
                      + (m_https ? "Strict-Transport-Security: max-age=31536000\r\n" : "")
                      + (odpowiedz.kod == 405 ? "Allow: GET, HEAD, POST\r\n" : "")
                      + "Connection: close\r\n";
    bool pamiec = false;
    for (const auto& [nazwa, wartosc] : odpowiedz.naglowki) {
        dane += nazwa + ": " + wartosc + "\r\n";
        pamiec = pamiec || nazwa == "Cache-Control";
    }
    if (!pamiec) dane += "Cache-Control: no-store\r\n";
    dane += "\r\n";
    if (zTrescia) dane += odpowiedz.tresc;
    gniazdo->write(dane);
    gniazdo->disconnectFromHost();   // rozłączy po wysłaniu wszystkiego
}
