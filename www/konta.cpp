#include "konta.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimer>

#include "baza.h"
#include "poczta.h"

namespace {

constexpr int POWTORZENIA = 220000;
constexpr int DLUGOSC_SKROTU = 32;
constexpr int NAJKROTSZE_HASLO = 10;
constexpr int SESJA_GODZIN = 12;       // tyle bez żadnego kliknięcia
constexpr int PROBY_MINUT = 15;

// 32 losowe bajty z generatora systemowego (kryptograficznego)
QByteArray losowe()
{
    QByteArray bajty(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32*>(bajty.data()),
                                         reinterpret_cast<quint32*>(bajty.data() + bajty.size()));
    return bajty;
}

QByteArray losowyNumer()
{
    return losowe().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QByteArray policz(const QString& haslo, const QByteArray& sol, int powtorzenia)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha512, haslo.normalized(QString::NormalizationForm_C).toUtf8(),
                                              sol, powtorzenia, DLUGOSC_SKROTU);
}

QString adresEmail(const QJsonObject& dane)
{
    static const QRegularExpression wzor("^[^\\s@<>\"',;:\\\\()\\[\\]]{1,64}@[a-z0-9.-]{1,180}\\.[a-z]{2,24}$");
    const QString email = dane["email"].toString().trimmed().toLower();
    return wzor.match(email).hasMatch() ? email : QString();
}

// Imię, nazwisko i telefon – te same zasady co w aplikacji, bo stąd trafiają do jej bazy klientów.
// Zwraca opis błędu; pusty = dobrze.
QString odczytajDane(const QJsonObject& dane, QJsonObject& wiersz)
{
    static const QRegularExpression wzorNazwy("^[\\p{L}][\\p{L} .'’-]{0,49}$");
    static const QRegularExpression wzorTelefonu("^\\+?[0-9 -]{9,20}$");
    for (const QString& pole : {QString("imie"), QString("nazwisko")}) {
        const QString nazwa = dane[pole].toString().simplified();
        if (!wzorNazwy.match(nazwa).hasMatch()) return "Podaj imię i nazwisko.";
        wiersz[pole] = nazwa;
    }
    const QString telefon = dane["telefon"].toString().simplified();
    if (!wzorTelefonu.match(telefon).hasMatch() || telefon.count(QRegularExpression("\\d")) < 9) {
        return "Podaj numer telefonu, co najmniej 9 cyfr.";
    }
    wiersz["telefon"] = telefon;
    return {};
}

QString bladHasla(const QString& haslo)
{
    if (haslo.size() < NAJKROTSZE_HASLO) return QString("Hasło musi mieć co najmniej %1 znaków.").arg(NAJKROTSZE_HASLO);
    return haslo.size() > 200 ? "Hasło jest za długie." : QString();
}

const char* BAZA_NIE_DZIALA = "Konta chwilowo nie działają. Spróbuj za kilka minut.";
const char* ZA_DUZO_PROB = "Za dużo prób. Spróbuj ponownie za 15 minut.";

}  // namespace

Konta::Konta(Baza& baza, Poczta& poczta, const QString& adresStrony, const QString& regulamin, QObject* rodzic)
    : QObject(rodzic)
    , m_baza(baza)
    , m_poczta(poczta)
    , m_adresStrony(adresStrony)
    , m_regulamin(regulamin)
{
    auto* zegar = new QTimer(this);
    connect(zegar, &QTimer::timeout, this, &Konta::zapomnijStare);
    zegar->start(PROBY_MINUT * 60 * 1000);
}

// Wygasłe sesje i linki oraz stare próby logowania (z adresami IP) znikają z pamięci
void Konta::zapomnijStare()
{
    const QDateTime teraz = QDateTime::currentDateTimeUtc();
    m_sesje.removeIf([&](const auto& sesja) { return sesja->wygasa < teraz; });
    m_kody.removeIf([&](const auto& kod) { return kod->wygasa < teraz; });
    m_proby.removeIf([&](const auto& proby) { return proby->last() < teraz.addSecs(-PROBY_MINUT * 60); });
}

// ------------------------------------------------------------------ hasła, sesje, limity

QString Konta::skrotHasla(const QString& haslo)
{
    const QByteArray sol = losowe().left(16);
    return QString::number(POWTORZENIA) + '$' + QString::fromLatin1(sol.toBase64()) + '$'
         + QString::fromLatin1(policz(haslo, sol, POWTORZENIA).toBase64());
}

bool Konta::pasujeHaslo(const QString& haslo, const QString& skrot)
{
    const QStringList czesci = skrot.split('$');
    if (czesci.size() != 3) {
        policz(haslo, "nie ma takiego konta", POWTORZENIA);   // ten sam czas odpowiedzi, czy konto jest, czy nie
        return false;
    }
    return policz(haslo, QByteArray::fromBase64(czesci[1].toLatin1()), czesci[0].toInt()).toBase64() == czesci[2].toLatin1();
}

Konta::Sesja Konta::zalogowany(const Zapytanie& zapytanie)
{
    const auto sesja = m_sesje.find(zapytanie.ciastko("sesja"));
    if (!zapytanie.bezpieczne || sesja == m_sesje.end()) {
        return {};
    }
    if (sesja->wygasa < QDateTime::currentDateTimeUtc()) {
        m_sesje.erase(sesja);
        return {};
    }
    sesja->wygasa = QDateTime::currentDateTimeUtc().addSecs(SESJA_GODZIN * 3600);
    return *sesja;
}

Odpowiedz Konta::nowaSesja(const QString& idKonta, const QString& email, bool https)
{
    const QByteArray numer = losowyNumer();
    m_sesje.insert(numer, {idKonta, email, QDateTime::currentDateTimeUtc().addSecs(SESJA_GODZIN * 3600)});
    Odpowiedz odpowiedz = Odpowiedz::json({{"zalogowano", true}});
    // Bez daty ważności: ciastko znika z zamknięciem przeglądarki
    odpowiedz.naglowki.emplaceBack("Set-Cookie", "sesja=" + numer + "; Path=/; HttpOnly; SameSite=Strict" + (https ? "; Secure" : ""));
    return odpowiedz;
}

void Konta::zakonczSesje(const QString& idKonta)
{
    m_sesje.removeIf([&](const auto& sesja) { return sesja->idKonta == idKonta; });
    m_kody.removeIf([&](const auto& kod) { return kod->idKonta == idKonta; });
}

bool Konta::wolnoProbowac(const QString& klucz, int ile)
{
    const QDateTime odKiedy = QDateTime::currentDateTimeUtc().addSecs(-PROBY_MINUT * 60);
    QList<QDateTime>& proby = m_proby[klucz];
    proby.removeIf([&](const QDateTime& proba) { return proba < odKiedy; });
    proby.append(QDateTime::currentDateTimeUtc());
    return proby.size() <= ile;
}

void Konta::wyslijLink(const QString& idKonta, const QString& email, bool noweHaslo)
{
    const QByteArray numer = losowyNumer();
    m_kody.insert(numer, {idKonta, noweHaslo, QDateTime::currentDateTimeUtc().addSecs(noweHaslo ? 3600 : 48 * 3600)});
    // Kod za znakiem # – przeglądarka nie wysyła tej części adresu, więc nie zostaje w żadnych dziennikach
    const QString link = m_adresStrony + (noweHaslo ? "/konto/nowe-haslo#" : "/konto/potwierdz#") + QString::fromLatin1(numer);
    if (noweHaslo) {
        m_poczta.wyslij(email, "Nowe hasło do konta",
                        "Dzień dobry,\n\naby ustawić nowe hasło, otwórz ten link (działa przez godzinę):\n" + link
                            + "\n\nJeśli to nie Ty, zignoruj tę wiadomość. Dotychczasowe hasło dalej działa.\n");
    } else {
        m_poczta.wyslij(email, "Potwierdź swój adres e-mail",
                        "Dzień dobry,\n\naby dokończyć zakładanie konta, otwórz ten link (działa przez dwa dni):\n" + link
                            + "\n\nJeśli to nie Ty zakładasz konto, zignoruj tę wiadomość. Niepotwierdzone konto usuniemy po tygodniu.\n");
    }
}

// ------------------------------------------------------------------ adresy

bool Konta::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    static const QHash<QByteArray, Obsluzenie> adresy{
        {"zaloz", &Konta::zaloz}, {"potwierdz", &Konta::potwierdz}, {"zaloguj", &Konta::zaloguj},
        {"wyloguj", &Konta::wyloguj}, {"zmien", &Konta::zmien}, {"zmien-haslo", &Konta::zmienHaslo},
        {"przypomnij", &Konta::przypomnij}, {"ustaw-haslo", &Konta::ustawHaslo}, {"usun", &Konta::usun},
    };
    if (zapytanie.sciezka != "/api/konto" && !zapytanie.sciezka.startsWith("/api/konto/")) {
        return false;
    }
    const QByteArray co = zapytanie.sciezka.mid(11);
    if (zapytanie.metoda == "GET" && (co.isEmpty() || co == "moje-dane")) {
        podaj(zapytanie, odpowiedz, !co.isEmpty());
        return true;
    }
    const Obsluzenie obsluzenie = zapytanie.metoda == "POST" ? adresy.value(co) : nullptr;
    if (!obsluzenie) {
        return false;
    }
    if (!zapytanie.bezpieczne) {
        odpowiedz(Odpowiedz::blad(403, "Konta działają tylko przez bezpieczne połączenie (https)."));
        return true;
    }
    (this->*obsluzenie)(zapytanie.json(), zapytanie, odpowiedz);
    return true;
}

void Konta::podaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz, bool plik)
{
    const Sesja sesja = zalogowany(zapytanie);
    if (sesja.idKonta.isEmpty()) {
        odpowiedz(plik ? Odpowiedz::blad(401, "Najpierw się zaloguj.") : Odpowiedz::json({{"konto", QJsonValue()}}));
        return;
    }
    // Wszystko, co strona wie o kliencie, jednym zapytaniem – oprócz skrótu hasła
    m_baza.pobierz("konta?id=eq." + sesja.idKonta
                       + "&select=email,imie,nazwisko,telefon,regulamin,utworzono,"
                         "rezerwacje(id,oddzial,data_od,data_do,pozycje,cena,kaucja,status,utworzono),"
                         "wypozyczenia(id,oddzial,data_od,data_do,kaucja,status,"
                         "pozycje_wypozyczenia(cena,kara,data_zwrotu,sprzet(nazwa)))"
                         "&rezerwacje.order=data_od.desc&wypozyczenia.order=data_od.desc",
                   [this, sesja, odpowiedz, plik](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        if (wynik.wiersze.isEmpty()) {   // konto usunięte
            zakonczSesje(sesja.idKonta);
            odpowiedz(Odpowiedz::json({{"konto", QJsonValue()}}));
            return;
        }
        Odpowiedz dane = Odpowiedz::json({{"konto", wynik.wiersze.first()}});
        if (plik) dane.naglowki.emplaceBack("Content-Disposition", "attachment; filename=\"moje-dane.json\"");
        odpowiedz(dane);
    });
}

void Konta::zaloz(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString email = adresEmail(dane), haslo = dane["haslo"].toString();
    QJsonObject wiersz;
    QString blad = odczytajDane(dane, wiersz);
    if (email.isEmpty()) blad = "Podaj poprawny adres e-mail.";
    if (blad.isEmpty()) blad = bladHasla(haslo);
    if (blad.isEmpty() && !dane["zgoda"].toBool()) blad = "Żeby założyć konto, zaakceptuj regulamin.";
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    if (!wolnoProbowac("zakładanie " + zapytanie.adres, 10)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    wiersz["email"] = email;
    wiersz["haslo"] = skrotHasla(haslo);
    wiersz["regulamin"] = m_regulamin;
    wiersz["potwierdzone"] = !m_poczta.wysyla();   // bez poczty nie ma jak potwierdzić adresu
    const bool https = m_adresStrony.startsWith("https://");
    m_baza.dodaj("konta", wiersz, [this, email, https, odpowiedz](const Baza::Wynik& wynik) {
        if (wynik.powtorzone() && m_poczta.wysyla()) {
            // Strona nie zdradza, kto ma konto – dowie się tylko właściciel adresu
            m_poczta.wyslij(email, "Masz już konto", "Dzień dobry,\n\nna ten adres jest już założone konto. Zaloguj się: " + m_adresStrony
                                + "/konto\nNie pamiętasz hasła? Ustaw nowe: " + m_adresStrony + "/konto/przypomnij\n");
            odpowiedz(Odpowiedz::json({{"wyslano", email}}));
        } else if (wynik.powtorzone()) {
            odpowiedz(Odpowiedz::blad(409, "Konto z tym adresem już jest. Zaloguj się albo ustaw nowe hasło."));
        } else if (!wynik.ok || wynik.wiersze.isEmpty()) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
        } else if (m_poczta.wysyla()) {
            wyslijLink(wynik.wiersze.first()["id"].toString(), email, false);
            odpowiedz(Odpowiedz::json({{"wyslano", email}}));
        } else {
            odpowiedz(nowaSesja(wynik.wiersze.first()["id"].toString(), email, https));
        }
    });
}

void Konta::potwierdz(const QJsonObject& dane, const Zapytanie&, const Odpowiadanie& odpowiedz)
{
    const Kod kod = m_kody.value(dane["kod"].toString().toLatin1());
    if (kod.idKonta.isEmpty() || kod.noweHaslo || kod.wygasa < QDateTime::currentDateTimeUtc()) {
        odpowiedz(Odpowiedz::blad(400, "Ten link jest nieważny. Zaloguj się, a wyślemy nowy."));
        return;
    }
    m_baza.zmien("konta?id=eq." + kod.idKonta, {{"potwierdzone", true}}, [this, dane, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        m_kody.remove(dane["kod"].toString().toLatin1());
        odpowiedz(Odpowiedz::json({{"potwierdzone", true}}));
    });
}

void Konta::zaloguj(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString email = adresEmail(dane), haslo = dane["haslo"].toString().left(200);
    if (!wolnoProbowac("logowanie " + zapytanie.adres, 40)
        || !wolnoProbowac("logowanie " + zapytanie.adres + ' ' + email, 8)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    const bool https = m_adresStrony.startsWith("https://");
    m_baza.pobierz("konta?select=id,haslo,potwierdzone&email=eq." + Baza::zakodowany(email),
                   [this, email, haslo, https, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        const QJsonObject konto = wynik.wiersze.first().toObject();   // puste = nie ma takiego
        const QString id = konto["id"].toString();
        if (!pasujeHaslo(haslo, konto["haslo"].toString())) {
            odpowiedz(Odpowiedz::blad(403, "Zły adres e-mail albo hasło."));
        } else if (!konto["potwierdzone"].toBool()) {
            wyslijLink(id, email, false);
            odpowiedz(Odpowiedz::blad(403, "Najpierw potwierdź adres e-mail. Wysłaliśmy nowy link na " + email + "."));
        } else {
            m_baza.zmien("konta?id=eq." + id, {{"logowanie", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}},
                         [](const Baza::Wynik&) {});
            odpowiedz(nowaSesja(id, email, https));
        }
    });
}

void Konta::wyloguj(const QJsonObject&, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    m_sesje.remove(zapytanie.ciastko("sesja"));
    Odpowiedz wylogowany = Odpowiedz::json({{"wylogowano", true}});
    wylogowany.naglowki.emplaceBack("Set-Cookie", "sesja=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0");
    odpowiedz(wylogowany);
}

void Konta::zmien(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const Sesja sesja = zalogowany(zapytanie);
    QJsonObject wiersz;
    const QString blad = odczytajDane(dane, wiersz);
    if (sesja.idKonta.isEmpty() || !blad.isEmpty()) {
        odpowiedz(sesja.idKonta.isEmpty() ? Odpowiedz::blad(401, "Najpierw się zaloguj.") : Odpowiedz::blad(400, blad));
        return;
    }
    m_baza.zmien("konta?id=eq." + sesja.idKonta, wiersz, [odpowiedz](const Baza::Wynik& wynik) {
        odpowiedz(wynik.ok ? Odpowiedz::json({{"zapisano", true}}) : Odpowiedz::blad(503, BAZA_NIE_DZIALA));
    });
}

void Konta::sprawdzHaslo(const QString& haslo, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz,
                         const std::function<void(const Sesja& sesja)>& dalej)
{
    const Sesja sesja = zalogowany(zapytanie);
    if (sesja.idKonta.isEmpty()) {
        odpowiedz(Odpowiedz::blad(401, "Najpierw się zaloguj."));
        return;
    }
    if (!wolnoProbowac("hasło " + sesja.idKonta, 8)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    m_baza.pobierz("konta?select=haslo&id=eq." + sesja.idKonta, [haslo, sesja, odpowiedz, dalej](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
        } else if (!pasujeHaslo(haslo, wynik.wiersze.first()["haslo"].toString())) {
            odpowiedz(Odpowiedz::blad(403, "Złe hasło."));
        } else {
            dalej(sesja);
        }
    });
}

void Konta::zmienHaslo(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString nowe = dane["nowe"].toString(), blad = bladHasla(nowe);
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    const bool https = m_adresStrony.startsWith("https://");
    sprawdzHaslo(dane["haslo"].toString(), zapytanie, odpowiedz, [this, nowe, https, odpowiedz](const Sesja& sesja) {
        m_baza.zmien("konta?id=eq." + sesja.idKonta, {{"haslo", skrotHasla(nowe)}},
                     [this, sesja, https, odpowiedz](const Baza::Wynik& wynik) {
            if (!wynik.ok) {
                odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
                return;
            }
            zakonczSesje(sesja.idKonta);
            odpowiedz(nowaSesja(sesja.idKonta, sesja.email, https));
        });
    });
}

void Konta::przypomnij(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString email = adresEmail(dane);
    if (email.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, "Podaj poprawny adres e-mail."));
        return;
    }
    if (!wolnoProbowac("przypomnienie " + zapytanie.adres, 10) || !wolnoProbowac("przypomnienie " + email, 3)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    // Odpowiedź taka sama, czy konto jest, czy nie – strona nie zdradza, kto ma konto
    odpowiedz(Odpowiedz::json({{"wyslano", email}, {"poczta", m_poczta.wysyla()}}));
    m_baza.pobierz("konta?select=id&email=eq." + Baza::zakodowany(email), [this, email](const Baza::Wynik& wynik) {
        if (!wynik.wiersze.isEmpty()) wyslijLink(wynik.wiersze.first()["id"].toString(), email, true);
    });
}

void Konta::ustawHaslo(const QJsonObject& dane, const Zapytanie&, const Odpowiadanie& odpowiedz)
{
    const QString nowe = dane["nowe"].toString(), blad = bladHasla(nowe);
    const Kod kod = m_kody.value(dane["kod"].toString().toLatin1());
    if (kod.idKonta.isEmpty() || !kod.noweHaslo || kod.wygasa < QDateTime::currentDateTimeUtc()) {
        odpowiedz(Odpowiedz::blad(400, "Ten link jest nieważny. Poproś o nowy."));
        return;
    }
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    // Link przyszedł na ten adres, więc adres jest przy okazji potwierdzony
    m_baza.zmien("konta?id=eq." + kod.idKonta, {{"haslo", skrotHasla(nowe)}, {"potwierdzone", true}},
                 [this, kod, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        zakonczSesje(kod.idKonta);
        odpowiedz(Odpowiedz::json({{"zmieniono", true}}));
    });
}

void Konta::usun(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    sprawdzHaslo(dane["haslo"].toString(), zapytanie, odpowiedz, [this, odpowiedz](const Sesja& sesja) {
        // Rezerwacje znikają razem z kontem (db/schema.sql), sprzęt od razu jest znowu wolny
        m_baza.usun("konta?id=eq." + sesja.idKonta, [this, sesja, odpowiedz](const Baza::Wynik& wynik) {
            if (!wynik.ok) {
                odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
                return;
            }
            zakonczSesje(sesja.idKonta);
            odpowiedz(Odpowiedz::json({{"usunieto", true}}));
        });
    });
}
