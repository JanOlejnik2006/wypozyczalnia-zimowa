#include "baza.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {

constexpr int LIMIT_ZAPYTANIA_MS = 10000;
constexpr int WIERSZY_NARAZ = 1000;

}  // namespace

Baza::Baza(const QString& adres, const QString& klucz, QObject* rodzic)
    : QObject(rodzic)
    , m_adres(adres.endsWith('/') ? adres.chopped(1) : adres)
    , m_klucz(klucz)
    , m_siec(new QNetworkAccessManager(this))
{
}

QString Baza::zakodowany(const QString& tekst)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(tekst));
}

void Baza::pobierz(const QString& zapytanie, const Odbior& odbior)
{
    wyslij("GET", zapytanie, {}, odbior);
}

void Baza::pobierzWszystko(const QString& zapytanie, const Odbior& odbior)
{
    pobierzCzesc(zapytanie, {}, odbior);
}

void Baza::pobierzCzesc(const QString& zapytanie, const QJsonArray& dotad, const Odbior& odbior)
{
    pobierz(zapytanie + QString("&limit=%1&offset=%2").arg(WIERSZY_NARAZ).arg(dotad.size()),
            [this, zapytanie, dotad, odbior](Wynik wynik) {
        const bool pelna = wynik.wiersze.size() == WIERSZY_NARAZ;   // może być następna część
        QJsonArray razem = dotad;
        for (const QJsonValue& wiersz : std::as_const(wynik.wiersze)) razem.append(wiersz);
        if (wynik.ok && pelna) {
            pobierzCzesc(zapytanie, razem, odbior);
            return;
        }
        wynik.wiersze = razem;
        odbior(wynik);
    });
}

void Baza::dodaj(const QString& tabela, const QJsonObject& wiersz, const Odbior& odbior)
{
    wyslij("POST", tabela, wiersz, odbior);
}

void Baza::zmien(const QString& zapytanie, const QJsonObject& zmiany, const Odbior& odbior)
{
    Q_ASSERT(zapytanie.contains("=eq."));   // bez warunku zmieniłoby całą tabelę
    wyslij("PATCH", zapytanie, zmiany, odbior);
}

void Baza::usun(const QString& zapytanie, const Odbior& odbior)
{
    Q_ASSERT(zapytanie.contains("=eq."));
    wyslij("DELETE", zapytanie, {}, odbior);
}

void Baza::wywolaj(const QString& funkcja, const Odbior& odbior)
{
    wyslij("POST", "rpc/" + funkcja, {}, odbior);
}

void Baza::wyslij(const QByteArray& metoda, const QString& zapytanie, const QJsonObject& tresc, const Odbior& odbior)
{
    QNetworkRequest doBazy(QUrl(m_adres + "/rest/v1/" + zapytanie));
    doBazy.setRawHeader("apikey", m_klucz.toUtf8());
    // Domyślny podpis Qt („Mozilla/5.0”) wygląda jak przeglądarka, a jej Supabase nie wpuszcza z kluczem tajnym
    doBazy.setHeader(QNetworkRequest::UserAgentHeader, "wypozyczalnia-www");
    doBazy.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    doBazy.setRawHeader("Prefer", "return=representation");
    doBazy.setTransferTimeout(LIMIT_ZAPYTANIA_MS);
    const QByteArray dane = metoda == "POST" || metoda == "PATCH" ? QJsonDocument(tresc).toJson(QJsonDocument::Compact)
                                                                  : QByteArray();
    QNetworkReply* odpowiedz = m_siec->sendCustomRequest(doBazy, metoda, dane);
    connect(odpowiedz, &QNetworkReply::finished, this, [odpowiedz, zapytanie, odbior] {
        odpowiedz->deleteLater();
        Wynik wynik;
        wynik.kod = odpowiedz->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        wynik.ok = odpowiedz->error() == QNetworkReply::NoError;
        const QJsonDocument tresc = QJsonDocument::fromJson(odpowiedz->readAll());
        wynik.wiersze = tresc.array();
        if (!wynik.ok) {   // w dzienniku tylko tabela i opis – bez danych klientów
            qWarning("Baza (%s): %d %s", qPrintable(zapytanie.section('?', 0, 0)), wynik.kod,
                     qPrintable(wynik.kod ? tresc["message"].toString() : odpowiedz->errorString()));
        }
        odbior(wynik);
    });
}
