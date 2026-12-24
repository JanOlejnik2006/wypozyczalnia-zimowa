#include "dane/siec_oddzialow.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QUrl>

#include "dane/kolejka_sync.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/wypozyczalnia.h"

namespace {

constexpr int LIMIT_ZAPYTANIA_MS = 10000;

QString zakodowany(const QString& tekst)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(tekst));
}

}  // namespace

SiecOddzialow::SiecOddzialow(const QString& adres, const QString& klucz, Wypozyczalnia& wypozyczalnia,
                             KolejkaSync& kolejka, QObject* rodzic)
    : QObject(rodzic)
    , m_adres(adres.endsWith('/') ? adres.chopped(1) : adres)
    , m_klucz(klucz)
    , m_wypozyczalnia(wypozyczalnia)
    , m_kolejka(kolejka)
    , m_siec(new QNetworkAccessManager(this))
{
    connect(&m_kolejka, &KolejkaSync::zmieniono, this, [this] { ++m_wersjaKolejki; });
}

void SiecOddzialow::pobierz(const QString& sciezka, QObject* kontekst, const WynikPobrania& wynik)
{
    QNetworkRequest zapytanie(QUrl(m_adres + "/rest/v1/" + sciezka));
    zapytanie.setRawHeader("apikey", m_klucz.toUtf8());
    zapytanie.setHeader(QNetworkRequest::UserAgentHeader, "wypozyczalnia");   // jak w serwer_supabase.cpp
    zapytanie.setTransferTimeout(LIMIT_ZAPYTANIA_MS);
    QNetworkReply* odpowiedz = m_siec->get(zapytanie);
    connect(odpowiedz, &QNetworkReply::finished, odpowiedz, &QObject::deleteLater);
    connect(odpowiedz, &QNetworkReply::finished, kontekst, [odpowiedz, wynik] {
        const int kod = odpowiedz->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (kod == 0) {
            wynik(false, {}, "brak połączenia z serwerem");
            return;
        }
        const QJsonDocument tresc = QJsonDocument::fromJson(odpowiedz->readAll());
        if (kod >= 400 || !tresc.isArray()) {
            wynik(false, {}, QString("błąd serwera HTTP %1: %2").arg(kod).arg(tresc["message"].toString()));
            return;
        }
        wynik(true, tresc.array(), QString());
    });
}

// ------------------------------------------------------------------ zmiany z innych oddziałów

void SiecOddzialow::pobierzZmiany()
{
    if (m_pobieranie || !m_kolejka.pusta()) {
        return;
    }
    m_pobieranie = true;
    const int wersja = m_wersjaKolejki;
    const QString oddzial = zakodowany(m_wypozyczalnia.oddzial());

    // Zwroty przed sprzętem: gdy inny oddział przyjmie coś między zapytaniami, sprzęt będzie nowszy,
    // a sztuki z otwartego u nas wypożyczenia i tak czekają na następne pobranie
    const QString zwroty = QString("pozycje_wypozyczenia?select=wypozyczenie_id,uid,data_zwrotu,oddzial_zwrotu,kara,"
                                   "wypozyczenia!inner(oddzial,status)&data_zwrotu=not.is.null"
                                   "&oddzial_zwrotu=neq.%1&wypozyczenia.oddzial=eq.%1").arg(oddzial);
    const QString sprzet = QString("sprzet?or=(lokalizacja.eq.%1,oddzial_macierzysty.eq.%1)&order=uid").arg(oddzial);
    const QString numer = QString("wypozyczenia?select=id&oddzial=eq.%1&order=id.desc&limit=1").arg(oddzial);

    pobierz(zwroty, this, [this, wersja, sprzet, numer](bool okZwroty, const QJsonArray& listaZwrotow, const QString&) {
        if (!okZwroty) {
            m_pobieranie = false;
            return;
        }
        pobierz(sprzet, this, [this, wersja, listaZwrotow, numer](bool okSprzet, const QJsonArray& listaSprzetu, const QString&) {
            if (!okSprzet) {
                m_pobieranie = false;
                return;
            }
            pobierz(numer, this, [this, wersja, listaZwrotow, listaSprzetu](bool okNumer, const QJsonArray& ostatnie, const QString&) {
                m_pobieranie = false;
                if (okNumer && !ostatnie.isEmpty()) {
                    m_wypozyczalnia.ustawNumerZSerwera(ostatnie.first()["id"].toString().section('-', -1).toInt());
                }
                // W międzyczasie coś zmieniono u nas – pobrane dane mogą być starsze niż nasze
                if (wersja != m_wersjaKolejki || !m_kolejka.pusta()) {
                    return;
                }
                QStringList opisy;
                QString blad;
                if (!m_wypozyczalnia.zastosujZSerwera(listaSprzetu, listaZwrotow, &opisy, &blad)) {
                    qWarning("Zmiany z serwera: %s", qPrintable(blad));
                    return;
                }
                if (!opisy.isEmpty()) {
                    emit zmieniono(opisy);
                }
            });
        });
    });
}

// ------------------------------------------------------------------ zwrot w innym oddziale

void SiecOddzialow::znajdzWypozyczenie(const QString& uid, QObject* kontekst, const WynikSzukania& wynik)
{
    const QString sciezka = QString("pozycje_wypozyczenia?select=uid,wypozyczenia(*,pozycje_wypozyczenia(*,sprzet(*)))"
                                    "&uid=eq.%1&data_zwrotu=is.null").arg(zakodowany(uid.trimmed().toUpper()));
    pobierz(sciezka, kontekst, [wynik](bool ok, const QJsonArray& wiersze, const QString& bladSieci) {
        if (!ok) {
            wynik(nullptr, bladSieci);
            return;
        }
        if (wiersze.isEmpty()) {
            wynik(nullptr, QString());
            return;
        }
        QString blad;
        std::unique_ptr<ObceWypozyczenie> znalezione = ObceWypozyczenie::zJson(wiersze.first()["wypozyczenia"].toObject(), &blad);
        wynik(std::move(znalezione), blad);
    });
}

// ------------------------------------------------------------------ zamawianie sprzętu

void SiecOddzialow::pobierzDostepne(QObject* kontekst, const WynikDostepnych& wynik)
{
    const QString sprzet = QString("sprzet?stan=eq.dostepny&lokalizacja=neq.%1&order=typ,nazwa")
                               .arg(zakodowany(m_wypozyczalnia.oddzial()));
    pobierz("zamowienia?select=uid&status=in.(nowe,wyslane)", kontekst,
            [this, kontekst, sprzet, wynik](bool okZamowien, const QJsonArray& zamowienia, const QString& bladZamowien) {
        if (!okZamowien) {
            wynik({}, bladZamowien);
            return;
        }
        QSet<QString> zamowione;
        for (const QJsonValue& z : zamowienia) {
            zamowione.insert(z["uid"].toString());
        }
        pobierz(sprzet, kontekst, [zamowione, wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
            std::vector<std::unique_ptr<Sprzet>> dostepne;
            for (const QJsonValue& wiersz : wiersze) {
                std::unique_ptr<Sprzet> sztuka = KolejkaSync::sprzetZWiersza(wiersz.toObject());
                if (sztuka && !zamowione.contains(sztuka->uid())) dostepne.push_back(std::move(sztuka));
            }
            wynik(std::move(dostepne), ok ? QString() : blad);
        });
    });
}

void SiecOddzialow::pobierzZamowienia(QObject* kontekst, const WynikZamowien& wynik)
{
    const QString sciezka = QString("zamowienia?select=*,sprzet(*)&or=(z_oddzialu.eq.%1,do_oddzialu.eq.%1)"
                                    "&order=utworzono.desc&limit=50").arg(zakodowany(m_wypozyczalnia.oddzial()));
    pobierz(sciezka, kontekst, [wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
        std::vector<Zamowienie> zamowienia;
        for (const QJsonValue& wiersz : wiersze) {
            Zamowienie zamowienie;
            if (Zamowienie::zJson(wiersz.toObject(), zamowienie)) zamowienia.push_back(zamowienie);
        }
        wynik(std::move(zamowienia), ok ? QString() : blad);
    });
}
