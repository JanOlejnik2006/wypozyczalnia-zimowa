#include "dane/serwer_supabase.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace {

constexpr int CO_ILE_MS = 30000;          // ponowna próba / sprawdzenie połączenia
constexpr int LIMIT_ZAPYTANIA_MS = 10000;

// Domyślny podpis Qt („Mozilla/5.0”) wygląda jak przeglądarka, a jej Supabase nie wpuszcza z kluczem tajnym
const char* PODPIS = "wypozyczalnia";

}  // namespace

SerwerSupabase::SerwerSupabase(const QString& adres, const QString& klucz, KolejkaSync& kolejka, QObject* rodzic)
    : QObject(rodzic)
    , m_adres(adres.endsWith('/') ? adres.chopped(1) : adres)
    , m_klucz(klucz)
    , m_kolejka(kolejka)
    , m_siec(new QNetworkAccessManager(this))
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(CO_ILE_MS);
    connect(m_timer, &QTimer::timeout, this, &SerwerSupabase::wyslijNastepna);
    // Nowa operacja w kolejce – wysyłka od razu, bez czekania na timer
    connect(&m_kolejka, &KolejkaSync::zmieniono, this, [this] {
        if (!m_zajety) QTimer::singleShot(0, this, &SerwerSupabase::wyslijNastepna);
    });
}

void SerwerSupabase::uruchom()
{
    m_timer->start();
    wyslijNastepna();
}

SerwerSupabase::Stan SerwerSupabase::stan() const
{
    return m_stan;
}

QString SerwerSupabase::opisStanu() const
{
    return m_opis;
}

void SerwerSupabase::ustawStan(Stan stan, const QString& opis)
{
    QString nowyOpis = opis;
    if (nowyOpis.isEmpty()) {
        nowyOpis = stan == Stan::Online ? "online" : stan == Stan::Offline ? "offline" : "łączenie…";
    }
    if (stan == m_stan && nowyOpis == m_opis) {
        return;
    }
    m_stan = stan;
    m_opis = nowyOpis;
    emit stanZmieniony();
}

// ------------------------------------------------------------------ zapytania jednej operacji

std::vector<SerwerSupabase::Zapytanie> SerwerSupabase::zapytania(const KolejkaSync::Operacja& operacja,
                                                                 const QString& oddzial)
{
    const QJsonArray sprzet = operacja.dane.value("sprzet").toArray();
    const QJsonArray powiazany = operacja.dane.value("sprzet_powiazany").toArray();
    QJsonObject wypozyczenie = operacja.dane.value("wypozyczenie").toObject();
    const QJsonArray pozycje = operacja.dane.value("pozycje").toArray();
    const QJsonArray wczesniejsze = operacja.dane.value("pozycje_wczesniejsze").toArray();
    const QJsonObject zamowienie = operacja.dane.value("zamowienie").toObject();

    // Oddziały, do których odwołują się wiersze – na serwerze muszą istnieć (klucze obce)
    QStringList idOddzialow{oddzial};
    for (const QJsonArray& lista : {sprzet, powiazany}) {
        for (const QJsonValue& s : lista) {
            idOddzialow << s["oddzial_macierzysty"].toString() << s["lokalizacja"].toString();
        }
    }
    if (!wypozyczenie.isEmpty()) {
        idOddzialow << wypozyczenie["oddzial"].toString();
    }
    for (const QJsonArray& lista : {pozycje, wczesniejsze}) {
        for (const QJsonValue& p : lista) {
            if (p["oddzial_zwrotu"].isString()) idOddzialow << p["oddzial_zwrotu"].toString();
        }
    }
    if (!zamowienie.isEmpty()) {
        idOddzialow << zamowienie["z_oddzialu"].toString() << zamowienie["do_oddzialu"].toString();
    }
    idOddzialow.removeAll(QString());
    idOddzialow.removeDuplicates();
    QJsonArray oddzialy;
    for (const QString& id : idOddzialow) {
        oddzialy.append(QJsonObject{{"id", id}, {"nazwa", id}});
    }

    // Kolumny pominięte w wierszu przy nadpisywaniu zostają na serwerze bez zmian
    if (wypozyczenie.value("status").toString() == "otwarte") {
        wypozyczenie.remove("status");
    }
    QJsonArray zwrocone;
    QJsonArray niezwrocone;
    for (const QJsonValue& p : pozycje) {
        QJsonObject wiersz = p.toObject();
        if (wiersz.value("data_zwrotu").isString()) {
            zwrocone.append(wiersz);
        } else {
            wiersz.remove("data_zwrotu");
            wiersz.remove("oddzial_zwrotu");
            wiersz.remove("kara");
            niezwrocone.append(wiersz);
        }
    }

    std::vector<Zapytanie> wynik;
    auto dodaj = [&wynik](const QString& tabela, const QJsonArray& wiersze, bool nadpisz) {
        if (!wiersze.isEmpty()) wynik.push_back({tabela, wiersze, nadpisz});
    };
    dodaj("oddzialy", oddzialy, false);   // istniejących (z nazwą i adresem) nie ruszamy
    dodaj("sprzet", sprzet, true);
    dodaj("sprzet", powiazany, false);
    if (!wypozyczenie.isEmpty()) {
        dodaj("wypozyczenia", {wypozyczenie}, true);
    }
    dodaj("pozycje_wypozyczenia", wczesniejsze, false);
    dodaj("pozycje_wypozyczenia", zwrocone, true);
    dodaj("pozycje_wypozyczenia", niezwrocone, true);
    if (!zamowienie.isEmpty()) {
        dodaj("zamowienia", {zamowienie}, true);
    }
    const QJsonObject log{
        {"id_operacji", operacja.id},
        {"oddzial", oddzial},
        {"typ", operacja.typ},
        {"uid", operacja.uid.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(operacja.uid)},
        // ze strefą czasową (np. +01:00) – bez niej serwer uznałby czas za UTC
        {"czas", operacja.czas.toOffsetFromUtc(operacja.czas.offsetFromUtc()).toString(Qt::ISODate)},
        {"dane", operacja.dane},
    };
    wynik.push_back({"operacje", QJsonArray{log}, false});
    return wynik;
}

// ------------------------------------------------------------------ wysyłanie

void SerwerSupabase::wyslijNastepna()
{
    if (m_zajety) {
        return;
    }
    if (m_kolejka.pusta()) {
        sprawdzPolaczenie();
        return;
    }
    m_zajety = true;
    m_doWyslania = zapytania(m_kolejka.operacje().front(), m_kolejka.oddzial());
    wyslijZapytanie();
}

void SerwerSupabase::wyslijZapytanie()
{
    if (m_doWyslania.empty()) {
        // Cała operacja na serwerze – usunięcie z kolejki i od razu następna
        QString blad;
        const bool usunieta = m_kolejka.usunPierwsza(&blad);   // m_zajety jeszcze true – bez podwójnej wysyłki
        m_zajety = false;
        if (!usunieta) {
            ustawStan(Stan::Blad, "błąd kolejki: " + blad);
            return;
        }
        ustawStan(Stan::Online);
        if (!m_kolejka.pusta()) {
            QTimer::singleShot(0, this, &SerwerSupabase::wyslijNastepna);
        } else {
            emit zsynchronizowano();
        }
        return;
    }

    const Zapytanie z = m_doWyslania.front();
    QNetworkRequest zapytanie(QUrl(m_adres + "/rest/v1/" + z.tabela));
    zapytanie.setRawHeader("apikey", m_klucz.toUtf8());
    zapytanie.setHeader(QNetworkRequest::UserAgentHeader, PODPIS);
    zapytanie.setRawHeader("Content-Type", "application/json");
    zapytanie.setRawHeader("Prefer", z.nadpisz ? "resolution=merge-duplicates,return=minimal"
                                               : "resolution=ignore-duplicates,return=minimal");
    zapytanie.setTransferTimeout(LIMIT_ZAPYTANIA_MS);

    QNetworkReply* odpowiedz = m_siec->post(zapytanie, QJsonDocument(z.wiersze).toJson(QJsonDocument::Compact));
    connect(odpowiedz, &QNetworkReply::finished, this, [this, odpowiedz] {
        odpowiedz->deleteLater();
        if (!obsluzOdpowiedz(odpowiedz)) {
            m_doWyslania.clear();
            m_zajety = false;   // operacja zostaje w kolejce, ponowna próba z timera
            return;
        }
        m_doWyslania.erase(m_doWyslania.begin());
        wyslijZapytanie();
    });
}

void SerwerSupabase::sprawdzPolaczenie()
{
    QNetworkRequest zapytanie(QUrl(m_adres + "/rest/v1/oddzialy?select=id&limit=1"));
    zapytanie.setRawHeader("apikey", m_klucz.toUtf8());
    zapytanie.setHeader(QNetworkRequest::UserAgentHeader, PODPIS);
    zapytanie.setTransferTimeout(LIMIT_ZAPYTANIA_MS);
    m_zajety = true;
    QNetworkReply* odpowiedz = m_siec->get(zapytanie);
    connect(odpowiedz, &QNetworkReply::finished, this, [this, odpowiedz] {
        odpowiedz->deleteLater();
        m_zajety = false;
        if (obsluzOdpowiedz(odpowiedz)) {
            ustawStan(Stan::Online);
            if (m_kolejka.pusta()) emit zsynchronizowano();
        }
        // Operacja dopisana w czasie sprawdzania – wysyłka od razu
        if (!m_kolejka.pusta()) {
            wyslijNastepna();
        }
    });
}

bool SerwerSupabase::obsluzOdpowiedz(QNetworkReply* odpowiedz)
{
    const int kod = odpowiedz->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (kod == 0) {
        // Brak odpowiedzi serwera: brak internetu, zły adres, przekroczony czas
        ustawStan(Stan::Offline);
        return false;
    }
    if (kod >= 400) {
        // PostgREST zwraca {"message": "...", "details": ...}
        const QJsonObject tresc = QJsonDocument::fromJson(odpowiedz->readAll()).object();
        QString opis = tresc.value("message").toString();
        if (opis.isEmpty()) opis = odpowiedz->errorString();
        if (kod == 401 || kod == 403) opis = "zły klucz w secrets.txt (" + opis + ")";
        ustawStan(Stan::Blad, QString("błąd HTTP %1: %2").arg(kod).arg(opis));
        return false;
    }
    return true;
}
