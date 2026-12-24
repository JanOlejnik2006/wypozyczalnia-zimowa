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

#include "dane/repozytorium.h"

namespace {

constexpr int LIMIT_NAGLOWKA = 8 * 1024;      // bajtów
constexpr int LIMIT_POLACZENIA_MS = 15000;    // przeglądarka, która się nie odzywa, nie trzyma połączenia
constexpr int LIMIT_BAZY_MS = 10000;
constexpr int WIERSZY_NARAZ = 1000;           // Supabase nie odda więcej w jednej odpowiedzi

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

// Buty narciarskie i snowboardowe to w programie jeden typ – różnią się nazwą
QString rodzaj(const QString& typ, const QString& nazwa)
{
    if (typ != "buty") {
        return typ;
    }
    return nazwa.contains("snowboard", Qt::CaseInsensitive) ? "buty-snowboardowe" : "buty-narciarskie";
}

QJsonObject opisCennika(const Cennik& cennik)
{
    QJsonObject wynik;
    const QStringList typy = cennik.typy();
    for (const QString& typ : typy) {
        const Cennik::Stawka stawka = cennik.stawka(typ);
        wynik[typ] = QJsonObject{{"godzina", stawka.cenaGodzina}, {"dzien", stawka.cenaDzien},
                                 {"weekend", stawka.cenaWeekend}, {"tydzien", stawka.cenaTydzien},
                                 {"kaucja", stawka.kaucja}};
    }
    return wynik;
}

QJsonArray opisKompletow(const Cennik& cennik)
{
    QJsonArray wynik;
    for (const Cennik::Komplet& komplet : cennik.komplety()) {
        wynik.append(QJsonObject{{"nazwa", komplet.nazwa}, {"typy", QJsonArray::fromStringList(komplet.typy)},
                                 {"rabat", komplet.rabatProcent}});
    }
    return wynik;
}

// Siedem dni od poniedziałku: ["8:00","18:00"] albo null = zamknięte
QJsonArray opisGodzin(const Oddzial& oddzial)
{
    QJsonArray tydzien;
    for (int dzien = 1; dzien <= 7; ++dzien) {
        const Oddzial::Godziny godziny = oddzial.godziny(dzien);
        if (godziny.otwarte()) {
            tydzien.append(QJsonArray{godziny.otwarcie.toString("H:mm"), godziny.zamkniecie.toString("H:mm")});
        } else {
            tydzien.append(QJsonValue());
        }
    }
    return tydzien;
}

}  // namespace

SerwerWww::SerwerWww(const QString& adresBazy, const QString& klucz, const QByteArray& strona, Repozytorium& pliki,
                     QObject* rodzic)
    : QObject(rodzic)
    , m_adresBazy(adresBazy.endsWith('/') ? adresBazy.chopped(1) : adresBazy)
    , m_klucz(klucz)
    , m_strona(strona)
    , m_pliki(pliki)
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

bool SerwerWww::wczytajPliki(QString* bladOdczytu)
{
    // Polimorfizm: Repozytorium& – serwer nie wie, że dane są w plikach tekstowych
    Cennik cennik;
    std::vector<Oddzial> informacje;
    if (!m_pliki.wczytajCennik(cennik, bladOdczytu) || !m_pliki.wczytajOddzialy(informacje, bladOdczytu)) {
        return false;
    }
    m_cennik = cennik;
    m_informacje = std::move(informacje);
    return true;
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

// ------------------------------------------------------------------ dane z bazy i z plików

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
    QString bladOdczytu;
    if (!wczytajPliki(&bladOdczytu)) {
        qWarning("Dane: %s", qPrintable(bladOdczytu));
    }
    pobierz("oddzialy?select=id,nazwa,adres&order=nazwa", [this](bool ok, const QJsonArray& oddzialy) {
        if (ok) {
            pobierzSprzet(oddzialy, {}, 0);
        } else {
            zakonczPobieranie(false);
        }
    });
}

void SerwerWww::pobierzSprzet(const QJsonArray& oddzialy, const Wolne& dotad, int odWiersza)
{
    const QString zapytanie = QString("sprzet?select=typ,nazwa,cechy,lokalizacja,stan&stan=not.in.(uszkodzony,zgubiony)"
                                      "&order=uid&limit=%1&offset=%2").arg(WIERSZY_NARAZ).arg(odWiersza);
    pobierz(zapytanie, [this, oddzialy, dotad, odWiersza](bool ok, const QJsonArray& sztuki) {
        if (!ok) {
            zakonczPobieranie(false);
            return;
        }
        Wolne wolne = dotad;
        for (const QJsonValue& sztuka : sztuki) {
            const QJsonValue cechy = sztuka["cechy"];
            const QJsonValue rozmiar = cechy["rozmiar"].isUndefined() ? cechy["dlugosc"] : cechy["rozmiar"];
            int& ile = wolne[{sztuka["lokalizacja"].toString(), rodzaj(sztuka["typ"].toString(), sztuka["nazwa"].toString()),
                              rozmiar.toVariant().toString()}];
            if (sztuka["stan"].toString() == "dostepny") {
                ++ile;
            }
        }
        if (sztuki.size() == WIERSZY_NARAZ) {   // pełna porcja – może być następna
            pobierzSprzet(oddzialy, wolne, odWiersza + WIERSZY_NARAZ);
            return;
        }
        m_oddzialy = oddzialy;
        m_wolne = wolne;
        m_pobrano = QDateTime::currentDateTimeUtc();
        zakonczPobieranie(true);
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
    QJsonArray sprzet;
    for (auto i = m_wolne.cbegin(); i != m_wolne.cend(); ++i) {
        sprzet.append(QJsonObject{{"oddzial", i.key()[0]}, {"rodzaj", i.key()[1]}, {"rozmiar", i.key()[2]},
                                  {"wolne", i.value()}});
    }
    Odpowiedz odpowiedz;
    odpowiedz.tresc = QJsonDocument(QJsonObject{
        {"pobrano", m_pobrano.toString(Qt::ISODate)},
        {"aktualne", m_aktualne},
        {"oddzialy", opisOddzialow()},
        {"sprzet", sprzet},
        {"cennik", opisCennika(m_cennik)},
        {"komplety", opisKompletow(m_cennik)},
        {"doplataZaZwrot", m_cennik.oplaty().zwrotWInnymOddziale},
    }).toJson(QJsonDocument::Compact);
    return odpowiedz;
}

QJsonArray SerwerWww::opisOddzialow() const
{
    QJsonArray wynik;
    for (const QJsonValue& zBazy : m_oddzialy) {
        QJsonObject oddzial = zBazy.toObject();
        for (const Oddzial& informacje : m_informacje) {
            if (informacje.id() != oddzial["id"].toString()) continue;
            oddzial["telefon"] = informacje.telefon();
            if (informacje.maPolozenie()) oddzial["polozenie"] = QJsonArray{informacje.szerokosc(), informacje.dlugosc()};
            if (informacje.maGodziny()) oddzial["godziny"] = opisGodzin(informacje);
        }
        wynik.append(oddzial);
    }
    return wynik;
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
