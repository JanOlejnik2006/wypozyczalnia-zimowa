#include "serwer_www.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <utility>

namespace {

constexpr int LIMIT_NAGLOWKA = 8 * 1024;      // bajtów
constexpr int LIMIT_POLACZENIA_MS = 15000;    // przeglądarka, która się nie odzywa, nie trzyma połączenia
constexpr int LIMIT_BAZY_MS = 10000;

QByteArray opisKodu(int kod)
{
    switch (kod) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 431: return "Request Header Fields Too Large";
    default:  return "Service Unavailable";
    }
}

SerwerWww::Odpowiedz blad(int kod, const QString& opis)
{
    SerwerWww::Odpowiedz odpowiedz;
    odpowiedz.kod = kod;
    odpowiedz.tresc = QJsonDocument(QJsonObject{{"blad", opis}}).toJson(QJsonDocument::Compact);
    return odpowiedz;
}

}  // namespace

SerwerWww::SerwerWww(const QString& adresBazy, const QString& klucz, const QByteArray& strona, QObject* rodzic)
    : QObject(rodzic)
    , m_adresBazy(adresBazy.endsWith('/') ? adresBazy.chopped(1) : adresBazy)
    , m_klucz(klucz)
    , m_strona(strona)
    , m_serwer(new QTcpServer(this))
    , m_siec(new QNetworkAccessManager(this))
{
    connect(m_serwer, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* polaczenie = m_serwer->nextPendingConnection()) {
            connect(polaczenie, &QTcpSocket::disconnected, polaczenie, &QObject::deleteLater);
            connect(polaczenie, &QObject::destroyed, this, [this, polaczenie] { m_naglowki.remove(polaczenie); });
            connect(polaczenie, &QTcpSocket::readyRead, this, [this, polaczenie] { odbierz(polaczenie); });
            QTimer::singleShot(LIMIT_POLACZENIA_MS, polaczenie, &QTcpSocket::abort);
            m_naglowki.insert(polaczenie, QByteArray());
        }
    });
}

bool SerwerWww::uruchom(const QHostAddress& adres, quint16 port, QString* bladStartu)
{
    if (m_serwer->listen(adres, port)) {
        return true;
    }
    if (bladStartu) *bladStartu = m_serwer->errorString();
    return false;
}

quint16 SerwerWww::port() const
{
    return m_serwer->serverPort();
}

void SerwerWww::ustawWaznosc(int ms)
{
    m_waznoscMs = ms;
}

// ------------------------------------------------------------------ HTTP

void SerwerWww::odbierz(QTcpSocket* polaczenie)
{
    if (!m_naglowki.contains(polaczenie)) {
        polaczenie->readAll();   // zapytanie już obsłużone, reszta nas nie interesuje
        return;
    }
    QByteArray& naglowek = m_naglowki[polaczenie];
    naglowek += polaczenie->read(LIMIT_NAGLOWKA + 1 - naglowek.size());
    const qsizetype koniec = naglowek.indexOf("\r\n\r\n");
    if (koniec < 0 && naglowek.size() <= LIMIT_NAGLOWKA) {
        return;   // jeszcze nie całość
    }
    const QList<QByteArray> linia = naglowek.left(naglowek.indexOf("\r\n")).split(' ');
    m_naglowki.remove(polaczenie);
    if (koniec < 0) {
        wyslij(polaczenie, blad(431, "za długie zapytanie"));
    } else if (linia.size() != 3 || !linia[2].startsWith("HTTP/1.")) {
        wyslij(polaczenie, blad(400, "niepoprawne zapytanie"));
    } else {
        obsluz(polaczenie, linia[0], linia[1].split('?').first());   // bez parametrów
    }
}

void SerwerWww::obsluz(QTcpSocket* polaczenie, const QByteArray& metoda, const QByteArray& sciezka)
{
    const bool zTrescia = metoda != "HEAD";
    if (metoda != "GET" && metoda != "HEAD") {
        wyslij(polaczenie, blad(405, "tylko odczyt"));
    } else if (sciezka == "/" || sciezka == "/index.html") {
        wyslij(polaczenie, {200, "text/html; charset=utf-8", m_strona}, zTrescia);
    } else if (sciezka == "/api/dostepnosc") {
        podajDostepnosc(polaczenie, zTrescia);
    } else {
        wyslij(polaczenie, blad(404, "nie ma takiej strony"), zTrescia);
    }
}

void SerwerWww::wyslij(QTcpSocket* polaczenie, const Odpowiedz& odpowiedz, bool zTrescia)
{
    QByteArray dane = "HTTP/1.1 " + QByteArray::number(odpowiedz.kod) + " " + opisKodu(odpowiedz.kod) + "\r\n"
                      + "Content-Type: " + odpowiedz.typ + "\r\n"
                      + "Content-Length: " + QByteArray::number(odpowiedz.tresc.size()) + "\r\n"
                      + "Cache-Control: no-store\r\n"
                      + "X-Content-Type-Options: nosniff\r\n"
                      + (odpowiedz.kod == 405 ? "Allow: GET, HEAD\r\n" : "")
                      + "Connection: close\r\n\r\n";
    if (zTrescia) dane += odpowiedz.tresc;
    polaczenie->write(dane);
    polaczenie->disconnectFromHost();   // rozłączy po wysłaniu wszystkiego
}

// ------------------------------------------------------------------ dane z bazy

void SerwerWww::podajDostepnosc(QTcpSocket* polaczenie, bool zTrescia)
{
    if (m_aktualne && m_pobrano.msecsTo(QDateTime::currentDateTimeUtc()) < m_waznoscMs) {
        wyslij(polaczenie, dostepnosc(), zTrescia);
        return;
    }
    m_czekajacy.append({polaczenie, zTrescia});   // kilka przeglądarek naraz = jedno pobranie z bazy
    if (!m_pobieranie) {
        pobierzZBazy();
    }
}

void SerwerWww::pobierzZBazy()
{
    m_pobieranie = true;
    pobierz("oddzialy?select=id,nazwa,adres&order=nazwa", [this](bool okOddzialy, const QJsonArray& oddzialy) {
        if (!okOddzialy) {
            zakonczPobieranie(false);
            return;
        }
        pobierz("dostepnosc?order=oddzial,typ,rozmiar", [this, oddzialy](bool ok, const QJsonArray& wiersze) {
            if (ok) {
                m_oddzialy = oddzialy;
                m_dostepnosc = wiersze;
                m_pobrano = QDateTime::currentDateTimeUtc();
            }
            zakonczPobieranie(ok);
        });
    });
}

void SerwerWww::zakonczPobieranie(bool ok)
{
    m_pobieranie = false;
    m_aktualne = ok;
    const Odpowiedz odpowiedz = dostepnosc();
    const QList<Czekajacy> czekajacy = std::exchange(m_czekajacy, {});
    for (const Czekajacy& c : czekajacy) {
        if (c.polaczenie) wyslij(c.polaczenie, odpowiedz, c.zTrescia);
    }
}

SerwerWww::Odpowiedz SerwerWww::dostepnosc() const
{
    if (!m_pobrano.isValid()) {
        return blad(503, "baza nie odpowiada");
    }
    Odpowiedz odpowiedz;
    odpowiedz.tresc = QJsonDocument(QJsonObject{
        {"pobrano", m_pobrano.toString(Qt::ISODate)},
        {"aktualne", m_aktualne},
        {"oddzialy", m_oddzialy},
        {"dostepnosc", m_dostepnosc},
    }).toJson(QJsonDocument::Compact);
    return odpowiedz;
}

void SerwerWww::pobierz(const QString& zapytanie, const WynikPobrania& wynik)
{
    QNetworkRequest doBazy(QUrl(m_adresBazy + "/rest/v1/" + zapytanie));
    doBazy.setRawHeader("apikey", m_klucz.toUtf8());
    doBazy.setTransferTimeout(LIMIT_BAZY_MS);
    QNetworkReply* odpowiedz = m_siec->get(doBazy);
    connect(odpowiedz, &QNetworkReply::finished, this, [odpowiedz, wynik] {
        odpowiedz->deleteLater();
        const QJsonDocument tresc = QJsonDocument::fromJson(odpowiedz->readAll());
        const bool ok = odpowiedz->error() == QNetworkReply::NoError && tresc.isArray();
        if (!ok) {
            qWarning("Baza: %s", qPrintable(odpowiedz->errorString()));
        }
        wynik(ok, tresc.array());
    });
}
