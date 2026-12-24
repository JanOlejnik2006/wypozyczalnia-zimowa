#include "mapa.h"

#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>
#include <QtMath>

namespace {

constexpr int LIMIT_ZAPYTANIA_MS = 15000;
constexpr qint64 LIMIT_PAMIECI = 200 * 1024 * 1024;   // bajtów na dysku
const char* LEAFLET = "https://unpkg.com/leaflet@1.9.4/dist/leaflet";
// Sumy kontrolne ze strony leafletjs.com – inny plik nie trafi do klientów
const char* SUMA_JS = "20nQCchB9co0qIjJZRGuk2/Z9VM+kNiyxNV1lvTlZBo=";
const char* SUMA_CSS = "p4NxAoJBhIIN+hmNHrzRCf9tD/miZyoHS5obTRR9BMY=";

}  // namespace

Mapa::Mapa(const QString& adresStrony, const QString& folderPamieci, QObject* rodzic)
    : QObject(rodzic)
    , m_adresStrony(adresStrony)
    , m_siec(new QNetworkAccessManager(this))
{
    auto* pamiec = new QNetworkDiskCache(m_siec);
    pamiec->setCacheDirectory(folderPamieci);
    pamiec->setMaximumCacheSize(LIMIT_PAMIECI);
    m_siec->setCache(pamiec);
}

bool Mapa::wPolsce(int zoom, int x, int y)
{
    // Numery kafelków: świat w rzucie Mercatora podzielony na 2^zoom × 2^zoom
    const double ile = std::pow(2.0, zoom);
    const auto kolumna = [ile](double dlugosc) { return qFloor((dlugosc + 180.0) / 360.0 * ile); };
    const auto rzad = [ile](double szerokosc) {
        return qFloor((1.0 - std::asinh(std::tan(qDegreesToRadians(szerokosc))) / M_PI) / 2.0 * ile);
    };
    return zoom >= 5 && zoom <= 18 && x >= kolumna(12.0) - 1 && x <= kolumna(26.0) + 1
        && y >= rzad(56.0) - 1 && y <= rzad(48.0) + 1;
}

bool Mapa::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    if (zapytanie.metoda != "GET" || !zapytanie.sciezka.startsWith("/mapa/")) {
        return false;
    }
    static const QRegularExpression wzorKafelka("^/mapa/(\\d{1,2})/(\\d{1,6})/(\\d{1,6})\\.png$");
    const QRegularExpressionMatch k = wzorKafelka.match(QString::fromLatin1(zapytanie.sciezka));
    if (zapytanie.sciezka == "/mapa/leaflet.js") {
        przekaz(QUrl(QString(LEAFLET) + ".js"), "text/javascript; charset=utf-8", SUMA_JS, odpowiedz);
    } else if (zapytanie.sciezka == "/mapa/leaflet.css") {
        przekaz(QUrl(QString(LEAFLET) + ".css"), "text/css; charset=utf-8", SUMA_CSS, odpowiedz);
    } else if (k.hasMatch() && wPolsce(k.captured(1).toInt(), k.captured(2).toInt(), k.captured(3).toInt())) {
        przekaz(QUrl("https://tile.openstreetmap.org" + QString::fromLatin1(zapytanie.sciezka.mid(5))), "image/png", {}, odpowiedz);
    } else {
        return false;
    }
    return true;
}

void Mapa::przekaz(const QUrl& skad, const QByteArray& typ, const QByteArray& suma, const Odpowiadanie& odpowiedz)
{
    QNetworkRequest pytanie(skad);
    const bool publiczna = m_adresStrony.startsWith("https://");
    pytanie.setHeader(QNetworkRequest::UserAgentHeader,
                      publiczna ? "StronaWypozyczalni/1.6 (+" + m_adresStrony + ")" : QString("StronaWypozyczalni/1.6 (proba lokalna)"));
    if (publiczna) pytanie.setRawHeader("Referer", m_adresStrony.toUtf8() + '/');
    pytanie.setTransferTimeout(LIMIT_ZAPYTANIA_MS);
    QNetworkReply* wynik = m_siec->get(pytanie);
    connect(wynik, &QNetworkReply::finished, this, [wynik, typ, suma, odpowiedz] {
        wynik->deleteLater();
        const QByteArray tresc = wynik->readAll();
        if (wynik->error() != QNetworkReply::NoError
            || (!suma.isEmpty() && QCryptographicHash::hash(tresc, QCryptographicHash::Sha256).toBase64() != suma)) {
            qWarning("Mapa: %s", qPrintable(wynik->error() ? wynik->errorString() : QString("zła suma kontrolna Leaflet")));
            odpowiedz(Odpowiedz::blad(502, "Mapa chwilowo niedostępna."));
            return;
        }
        Odpowiedz o;
        o.typ = typ;
        o.tresc = tresc;
        o.naglowki.emplaceBack("Cache-Control", "public, max-age=604800");   // tydzień
        odpowiedz(o);
    });
}
