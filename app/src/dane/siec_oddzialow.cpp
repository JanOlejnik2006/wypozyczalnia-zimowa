#include "dane/siec_oddzialow.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QRegularExpression>
#include <QUrl>

#include "dane/kolejka_sync.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

constexpr int LIMIT_ZAPYTANIA_MS = 10000;
constexpr int WIERSZY_NARAZ = 1000;

QString zakodowany(const QString& tekst)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(tekst));
}

// Wartość wewnątrz or=(…): w cudzysłowie, żeby przecinek ani nawias w niej nie dopisał własnego warunku
QString zacytowany(QString tekst)
{
    return zakodowany('"' + tekst.replace('\\', "\\\\").replace('"', "\\\"") + '"');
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
    wyslij("GET", sciezka, {}, kontekst, wynik);
}

void SiecOddzialow::pobierzWszystko(const QString& sciezka, QObject* kontekst, const WynikPobrania& wynik,
                                    const QJsonArray& dotad)
{
    const QString czesc = QString("&limit=%1&offset=%2").arg(WIERSZY_NARAZ).arg(dotad.size());
    pobierz(sciezka + czesc, kontekst,
            [this, sciezka, kontekst, wynik, dotad](bool ok, const QJsonArray& wiersze, const QString& blad) {
        if (!ok) {
            wynik(false, {}, blad);
            return;
        }
        QJsonArray razem = dotad;
        for (const QJsonValue& wiersz : wiersze) razem.append(wiersz);
        if (wiersze.size() < WIERSZY_NARAZ) {
            wynik(true, razem, QString());
        } else {
            pobierzWszystko(sciezka, kontekst, wynik, razem);
        }
    });
}

void SiecOddzialow::zmien(const QString& sciezka, const QJsonObject& zmiany, QObject* kontekst, const WynikPobrania& wynik)
{
    wyslij("PATCH", sciezka, QJsonDocument(zmiany).toJson(QJsonDocument::Compact), kontekst, wynik);
}

void SiecOddzialow::wyslij(const QByteArray& metoda, const QString& sciezka, const QByteArray& tresc, QObject* kontekst,
                           const WynikPobrania& wynik)
{
    QNetworkRequest zapytanie(QUrl(m_adres + "/rest/v1/" + sciezka));
    zapytanie.setRawHeader("apikey", m_klucz.toUtf8());
    zapytanie.setHeader(QNetworkRequest::UserAgentHeader, "wypozyczalnia");   // jak w serwer_supabase.cpp
    zapytanie.setTransferTimeout(LIMIT_ZAPYTANIA_MS);
    if (!tresc.isEmpty()) {
        zapytanie.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        zapytanie.setRawHeader("Prefer", "return=representation");
    }
    QNetworkReply* odpowiedz = m_siec->sendCustomRequest(zapytanie, metoda, tresc);
    connect(odpowiedz, &QNetworkReply::finished, odpowiedz, &QObject::deleteLater);
    connect(odpowiedz, &QNetworkReply::finished, kontekst, [odpowiedz, wynik] {
        const int kod = odpowiedz->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (kod == 0) {
            wynik(false, {}, "brak połączenia z serwerem");
            return;
        }
        const QJsonDocument tresc = QJsonDocument::fromJson(odpowiedz->readAll());
        if (kod == 401 || kod == 403) {
            wynik(false, {}, "klucz w secrets.txt nie ma dostępu do tych danych – potrzebny klucz tajny sb_secret_…");
            return;
        }
        if (kod == 404) {
            wynik(false, {}, "baza na serwerze nie ma jeszcze tych danych – trzeba uruchomić db/aktualizacja-1.6.0.sql");
            return;
        }
        if (kod == 400 && tresc["message"].toString().contains("column")) {   // baza sprzed rezerwacji przez telefon
            wynik(false, {}, "baza na serwerze nie zna jeszcze tych danych – trzeba uruchomić db/aktualizacja-1.7.0.sql");
            return;
        }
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
    // Liczą się tylko zwroty do wypożyczeń, które mamy jeszcze otwarte, więc od najniższego z ich numerów
    QString najstarsze;
    for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) {
        if (najstarsze.isEmpty() || w->id() < najstarsze) najstarsze = w->id();
    }
    const QString zwroty = QString("pozycje_wypozyczenia?select=wypozyczenie_id,uid,data_zwrotu,oddzial_zwrotu,kara,"
                                   "wypozyczenia!inner(oddzial,status)&data_zwrotu=not.is.null&oddzial_zwrotu=neq.%1"
                                   "&wypozyczenia.oddzial=eq.%1&wypozyczenie_id=gte.%2&order=wypozyczenie_id,uid")
                               .arg(oddzial, zakodowany(najstarsze));
    const QString sprzet = QString("sprzet?or=(lokalizacja.eq.%1,oddzial_macierzysty.eq.%1)&order=uid")
                               .arg(zacytowany(m_wypozyczalnia.oddzial()));
    const QString numer = QString("wypozyczenia?select=id&oddzial=eq.%1&order=id.desc&limit=1").arg(oddzial);

    const WynikPobrania poZwrotach = [this, wersja, sprzet, numer](bool okZwroty, const QJsonArray& listaZwrotow, const QString&) {
        if (!okZwroty) {
            m_pobieranie = false;
            return;
        }
        pobierzWszystko(sprzet, this, [this, wersja, listaZwrotow, numer](bool okSprzet, const QJsonArray& listaSprzetu, const QString&) {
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
    };
    if (!najstarsze.isEmpty()) {
        pobierzWszystko(zwroty, this, poZwrotach);
    } else {
        poZwrotach(true, {}, QString());
    }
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
    const QString sprzet = QString("sprzet?stan=eq.dostepny&lokalizacja=neq.%1&order=typ,nazwa,uid")
                               .arg(zakodowany(m_wypozyczalnia.oddzial()));
    pobierzWszystko("zamowienia?select=uid&status=in.(nowe,wyslane)&order=id", kontekst,
            [this, kontekst, sprzet, wynik](bool okZamowien, const QJsonArray& zamowienia, const QString& bladZamowien) {
        if (!okZamowien) {
            wynik({}, bladZamowien);
            return;
        }
        QSet<QString> zamowione;
        for (const QJsonValue& z : zamowienia) {
            zamowione.insert(z["uid"].toString());
        }
        pobierzWszystko(sprzet, kontekst, [zamowione, wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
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
                                    "&order=utworzono.desc&limit=50").arg(zacytowany(m_wypozyczalnia.oddzial()));
    pobierz(sciezka, kontekst, [wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
        std::vector<Zamowienie> zamowienia;
        for (const QJsonValue& wiersz : wiersze) {
            Zamowienie zamowienie;
            if (Zamowienie::zJson(wiersz.toObject(), zamowienie)) zamowienia.push_back(zamowienie);
        }
        wynik(std::move(zamowienia), ok ? QString() : blad);
    });
}

// ------------------------------------------------------------------ rezerwacje i konta ze strony WWW

void SiecOddzialow::pobierzRezerwacje(QObject* kontekst, const WynikRezerwacji& wynik)
{
    // Rezerwacja z wczoraj już wygasła, nawet jeśli serwer strony jeszcze jej nie oznaczył
    const QString sciezka = QString("rezerwacje?select=*,konta(imie,nazwisko,telefon)&oddzial=eq.%1&status=eq.nowa"
                                    "&data_od=gte.%2&order=data_od,id")
                                .arg(zakodowany(m_wypozyczalnia.oddzial()), m_wypozyczalnia.zegar().dzis().toString(Qt::ISODate));
    pobierz(sciezka, kontekst, [wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
        QList<Rezerwacja> rezerwacje;
        for (const QJsonValue& wiersz : wiersze) {
            Rezerwacja rezerwacja;
            if (Rezerwacja::zJson(wiersz.toObject(), rezerwacja)) rezerwacje.append(rezerwacja);
        }
        wynik(rezerwacje, ok ? QString() : blad);
    });
}

void SiecOddzialow::anulujRezerwacje(const QStringList& id, QObject* kontekst, const WynikAnulowania& wynik)
{
    // Warunek na status: klient mógł ją przed chwilą sam anulować
    QStringList numery;
    for (const QString& numer : id) numery << zacytowany(numer);
    zmien("rezerwacje?select=id&status=eq.nowa&id=in.(" + numery.join(',') + ")", {{"status", "anulowana"}}, kontekst,
          [wynik](bool ok, const QJsonArray& zmienione, const QString& blad) {
        QStringList anulowane;
        for (const QJsonValue& r : zmienione) anulowane << r["id"].toString();
        wynik(anulowane, ok ? QString() : blad);
    });
}

QJsonObject SiecOddzialow::wierszRezerwacji(const Rezerwacja::Dane& dane) const
{
    QString taryfa;
    const Wypozyczalnia::Wycena w = Wypozyczalnia::wycenRezerwacje(dane.pozycje, m_wypozyczalnia.cennik(), dane.od,
                                                                   int(dane.od.daysTo(dane.doDnia)), &taryfa);
    return {{"data_od", dane.od.toString(Qt::ISODate)}, {"data_do", dane.doDnia.toString(Qt::ISODate)},
            {"pozycje", Rezerwacja::pozycjeNaJson(dane.pozycje)}, {"taryfa", taryfa}, {"cena", w.cena}, {"kaucja", w.kaucja}};
}

void SiecOddzialow::dodajRezerwacje(const Rezerwacja::Dane& dane, QObject* kontekst, const WynikZapisu& wynik)
{
    QJsonObject wiersz = wierszRezerwacji(dane);
    wiersz["oddzial"] = m_wypozyczalnia.oddzial();
    wiersz["klient_imie"] = dane.klient.imie();
    wiersz["klient_nazwisko"] = dane.klient.nazwisko();
    wiersz["klient_telefon"] = dane.klient.telefon();
    if (dane.godzina.isValid()) wiersz["godzina"] = dane.godzina.toString("HH:mm");
    wyslij("POST", "rezerwacje?select=id", QJsonDocument(wiersz).toJson(QJsonDocument::Compact), kontekst,
           [wynik](bool ok, const QJsonArray& dodane, const QString& blad) {
        wynik(dodane.at(0)["id"].toString(), ok ? QString() : blad);
    });
}

void SiecOddzialow::zmienRezerwacje(const Rezerwacja& stara, const Rezerwacja::Dane& dane, QObject* kontekst, const WynikZapisu& wynik)
{
    QJsonObject zmiany = wierszRezerwacji(dane);
    if (dane.godzina.isValid() || stara.godzina().isValid()) {
        zmiany["godzina"] = dane.godzina.isValid() ? QJsonValue(dane.godzina.toString("HH:mm")) : QJsonValue();
    }
    zmien("rezerwacje?select=id&status=eq.nowa&id=eq." + zakodowany(stara.id()), zmiany, kontekst,
          [wynik, id = stara.id()](bool ok, const QJsonArray& zmienione, const QString& blad) {
        wynik(id, !ok ? blad : zmienione.isEmpty() ? "ta rezerwacja już nie czeka na odbiór" : QString());
    });
}

void SiecOddzialow::szukajKont(const QString& nazwisko, QObject* kontekst, const WynikKont& wynik)
{
    // Gwiazdka i procent znaczą w bazie „cokolwiek” – bez nich nie da się przejrzeć wszystkich kont naraz
    static const QRegularExpression znakiWzorca("[*%_\\\\]");
    const QString poczatek = QString(nazwisko).remove(znakiWzorca).trimmed();
    if (poczatek.isEmpty()) {
        wynik({}, QString());
        return;
    }
    const QString sciezka = QString("konta?select=id,imie,nazwisko,telefon&potwierdzone=is.true&nazwisko=ilike.%1*"
                                    "&order=nazwisko,imie&limit=20").arg(zakodowany(poczatek));
    pobierz(sciezka, kontekst, [wynik](bool ok, const QJsonArray& wiersze, const QString& blad) {
        std::vector<Klient> konta;
        for (const QJsonValue& w : wiersze) {
            konta.emplace_back(QString(), w["imie"].toString(), w["nazwisko"].toString(), w["telefon"].toString());
            konta.back().ustawKonto(w["id"].toString());
        }
        wynik(konta, ok ? QString() : blad);
    });
}
