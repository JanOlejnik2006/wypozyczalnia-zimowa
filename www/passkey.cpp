#include "passkey.h"

#include <QJsonArray>
#include <QRandomGenerator>
#include <QTimer>

#include "baza.h"
#include "konta.h"
#include "poczta.h"

namespace {

constexpr int WAZNE_MINUT = 5;
constexpr auto BASE64URL = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;
const char* NIE_WYSZLO = "Nie udało się zalogować kluczem dostępu. Spróbuj jeszcze raz albo użyj hasła.";
const char* BAZA_NIE_DZIALA = "Konta chwilowo nie działają. Spróbuj za kilka minut.";

QByteArray bajty(const QJsonValue& tekst)
{
    const auto wynik = QByteArray::fromBase64Encoding(tekst.toString().toLatin1(), BASE64URL | QByteArray::AbortOnBase64DecodingErrors);
    return wynik ? *wynik : QByteArray();
}

}  // namespace

Passkey::Passkey(Baza& baza, Konta& konta, Poczta& poczta, const QString& adresStrony, QObject* rodzic)
    : QObject(rodzic), m_baza(baza), m_konta(konta), m_poczta(poczta), m_podpis(adresStrony)
{
    auto* zegar = new QTimer(this);
    connect(zegar, &QTimer::timeout, this, [this] {
        m_wyzwania.removeIf([](const auto& w) { return w->wygasa < QDateTime::currentDateTimeUtc(); });
    });
    zegar->start(WAZNE_MINUT * 60 * 1000);
}

void Passkey::sprawdzBaze()
{
    if (!Podpis::dostepny()) return;
    m_baza.pobierz("klucze_dostepu?select=id&limit=1", [this](const Baza::Wynik& wynik) {
        m_jestTabela = wynik.ok;
        if (wynik.kod == 404) qWarning("Logowanie kluczem dostępu jest wyłączone: baza potrzebuje db/aktualizacja-1.8.0.sql");
    });
}

bool Passkey::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    static const QHash<QByteArray, void (Passkey::*)(const Zapytanie&, const Odpowiadanie&)> adresy{
        {"dodaj", &Passkey::dodaj}, {"zapisz", &Passkey::zapisz}, {"usun", &Passkey::usun}, {"zaloguj", &Passkey::zaloguj},
    };
    if (zapytanie.metoda == "GET" && zapytanie.sciezka == "/api/passkey") {
        podaj(zapytanie, odpowiedz);
        return true;
    }
    if (zapytanie.metoda != "POST" || !zapytanie.sciezka.startsWith("/api/passkey/")) return false;
    const QByteArray co = zapytanie.sciezka.mid(13);
    const auto obsluzenie = adresy.value(co);
    if (!obsluzenie && co != "wyzwanie") return false;
    if (!zapytanie.bezpieczne || !m_jestTabela) {
        odpowiedz(Odpowiedz::blad(403, "Klucze dostępu teraz nie działają. Zaloguj się hasłem."));
    } else if (!m_konta.wolnoProbowac("passkey " + zapytanie.adres, 60)) {
        odpowiedz(Odpowiedz::blad(429, "Za dużo prób. Spróbuj ponownie za 15 minut."));
    } else if (obsluzenie) {
        (this->*obsluzenie)(zapytanie, odpowiedz);
    } else {
        odpowiedz(Odpowiedz::json({{"wyzwanie", QString::fromLatin1(noweWyzwanie({}))}, {"domena", m_podpis.domena()}}));
    }
    return true;
}

QByteArray Passkey::noweWyzwanie(const QString& idKonta)
{
    QByteArray losowe(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32*>(losowe.data()),
                                         reinterpret_cast<quint32*>(losowe.data() + losowe.size()));
    const QByteArray numer = losowe.toBase64(BASE64URL);
    m_wyzwania.insert(numer, {idKonta, QDateTime::currentDateTimeUtc().addSecs(WAZNE_MINUT * 60)});
    return numer;
}

bool Passkey::zuzyjWyzwanie(const QByteArray& numer, const QString& idKonta)
{
    const auto znalezione = m_wyzwania.constFind(numer);
    if (znalezione == m_wyzwania.constEnd()) return false;
    const Wyzwanie wyzwanie = *znalezione;
    m_wyzwania.erase(znalezione);
    return wyzwanie.idKonta == idKonta && wyzwanie.wygasa >= QDateTime::currentDateTimeUtc();
}

// ------------------------------------------------------------------ klucze na koncie

void Passkey::podaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const bool dostepne = m_jestTabela && zapytanie.bezpieczne;
    const Konta::Sesja sesja = m_konta.zalogowany(zapytanie);
    if (!dostepne || sesja.idKonta.isEmpty()) {
        odpowiedz(Odpowiedz::json({{"dostepne", dostepne}, {"klucze", QJsonArray()}}));
        return;
    }
    m_baza.pobierz("klucze_dostepu?select=id,nazwa,utworzono,uzyto&order=utworzono&konto=eq." + sesja.idKonta,
                   [odpowiedz](const Baza::Wynik& wynik) {
        odpowiedz(wynik.ok ? Odpowiedz::json({{"dostepne", true}, {"klucze", wynik.wiersze}}) : Odpowiedz::blad(503, BAZA_NIE_DZIALA));
    });
}

void Passkey::dodaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    m_konta.sprawdzHaslo(zapytanie.json()["haslo"].toString().left(200), zapytanie, odpowiedz, [this, odpowiedz](const Konta::Sesja& sesja) {
        m_baza.pobierz("klucze_dostepu?select=id&konto=eq." + sesja.idKonta, [this, sesja, odpowiedz](const Baza::Wynik& wynik) {
            if (!wynik.ok) {
                odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
                return;
            }
            if (wynik.wiersze.size() >= MAKS_KLUCZY) {
                odpowiedz(Odpowiedz::blad(409, QString("Możesz mieć najwyżej %1 kluczy. Usuń któryś.").arg(MAKS_KLUCZY)));
                return;
            }
            QJsonArray sa;   // urządzenie, które ma już klucz, nie doda drugiego
            for (const QJsonValue& k : wynik.wiersze) sa.append(k["id"]);
            odpowiedz(Odpowiedz::json({{"wyzwanie", QString::fromLatin1(noweWyzwanie(sesja.idKonta))}, {"domena", m_podpis.domena()},
                                       {"konto", sesja.idKonta}, {"email", sesja.email}, {"klucze", sa}}));
        });
    });
}

void Passkey::zapisz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const Konta::Sesja sesja = m_konta.zalogowany(zapytanie);
    if (sesja.idKonta.isEmpty()) {
        odpowiedz(Odpowiedz::blad(401, "Najpierw się zaloguj."));
        return;
    }
    const QJsonObject dane = zapytanie.json();
    const QByteArray klient = bajty(dane["klient"]), klucz = bajty(dane["klucz"]), wyzwanie = Podpis::wyzwanie(klient);
    Podpis::Dane nowy;
    if (!zuzyjWyzwanie(wyzwanie, sesja.idKonta) || !m_podpis.nowy(klient, bajty(dane["urzadzenie"]), klucz, wyzwanie, nowy)) {
        odpowiedz(Odpowiedz::blad(400, "Nie udało się dodać klucza dostępu. Spróbuj jeszcze raz."));
        return;
    }
    const QString nazwa = dane["nazwa"].toString().simplified().left(40);
    const QJsonObject wiersz{{"id", QString::fromLatin1(nowy.id.toBase64(BASE64URL))}, {"konto", sesja.idKonta},
                             {"klucz", QString::fromLatin1(klucz.toBase64())}, {"licznik", nowy.licznik},
                             {"nazwa", nazwa.isEmpty() ? QString("Klucz dostępu") : nazwa}};
    m_baza.dodaj("klucze_dostepu", wiersz, [this, sesja, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(wynik.powtorzone() ? Odpowiedz::blad(409, "Ten klucz jest już dodany.") : Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        m_poczta.wyslij(sesja.email, "Nowy klucz dostępu",
                        "Dzień dobry,\n\ndo Twojego konta dodano logowanie kluczem dostępu (passkey).\n\n"
                        "Jeśli to nie Ty, ustaw na stronie nowe hasło („Nie pamiętam hasła”). To usunie wszystkie klucze"
                        " i wyloguje inne urządzenia.\n");
        odpowiedz(Odpowiedz::json({{"dodano", true}}));
    });
}

void Passkey::usun(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const Konta::Sesja sesja = m_konta.zalogowany(zapytanie);
    if (sesja.idKonta.isEmpty()) {
        odpowiedz(Odpowiedz::blad(401, "Najpierw się zaloguj."));
        return;
    }
    // Tylko własny
    m_baza.usun("klucze_dostepu?id=eq." + Baza::zakodowany(zapytanie.json()["id"].toString()) + "&konto=eq." + sesja.idKonta,
                [odpowiedz](const Baza::Wynik& wynik) {
        odpowiedz(!wynik.ok ? Odpowiedz::blad(503, BAZA_NIE_DZIALA)
                  : wynik.wiersze.isEmpty() ? Odpowiedz::blad(404, "Nie ma już takiego klucza.") : Odpowiedz::json({{"usunieto", true}}));
    });
}

// ------------------------------------------------------------------ logowanie

void Passkey::zaloguj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QJsonObject dane = zapytanie.json();
    const QByteArray klient = bajty(dane["klient"]), urzadzenie = bajty(dane["urzadzenie"]), podpis = bajty(dane["podpis"]);
    const QByteArray wyzwanie = Podpis::wyzwanie(klient), id = bajty(dane["id"]);
    if (id.isEmpty() || !zuzyjWyzwanie(wyzwanie, {})) {
        odpowiedz(Odpowiedz::blad(403, NIE_WYSZLO));
        return;
    }
    const QString numer = QString::fromLatin1(id.toBase64(BASE64URL));
    m_baza.pobierz("klucze_dostepu?select=konto,klucz,licznik,konta(email,potwierdzone)&id=eq." + numer,
                   [this, klient, urzadzenie, podpis, wyzwanie, numer, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        const QJsonObject klucz = wynik.wiersze.first().toObject();   // puste = nie ma takiego
        const QString konto = klucz["konto"].toString();
        const qint64 poprzednio = klucz["licznik"].toInteger();
        Podpis::Dane nowe;
        const bool dobry = !konto.isEmpty() && klucz["konta"]["potwierdzone"].toBool()
                           && m_podpis.logowanie(klient, urzadzenie, QByteArray::fromBase64(klucz["klucz"].toString().toLatin1()), podpis,
                                                 wyzwanie, nowe)
                           // Licznik, który nie rośnie, oznacza skopiowany klucz
                           && ((poprzednio == 0 && nowe.licznik == 0) || nowe.licznik > poprzednio);
        if (!dobry) {
            odpowiedz(Odpowiedz::blad(403, NIE_WYSZLO));
            return;
        }
        const QString teraz = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        m_baza.zmien("klucze_dostepu?id=eq." + numer, {{"licznik", nowe.licznik}, {"uzyto", teraz}}, [](const Baza::Wynik&) {});
        m_baza.zmien("konta?id=eq." + konto, {{"logowanie", teraz}}, [](const Baza::Wynik&) {});
        odpowiedz(m_konta.nowaSesja(konto, klucz["konta"]["email"].toString()));
    });
}
