#include "konta.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

#include "baza.h"
#include "poczta.h"

namespace {

constexpr int POWTORZENIA = 220000;
constexpr int DLUGOSC_SKROTU = 32;
constexpr int NAJKROTSZE_HASLO = 10;
constexpr int SESJA_GODZIN = 12;       // tyle bez żadnego kliknięcia
constexpr int SESJA_DNI = 7;           // a najdłużej tyle
constexpr int DOBA = 24 * 3600;
constexpr int WIADOMOSCI_NA_ADRES = 3;      // każdego rodzaju, na dobę
constexpr int WIADOMOSCI_Z_KOMPUTERA = 20;  // na dobę
constexpr int WIADOMOSCI_RAZEM = 300;       // linków do nowych kont na dobę; więcej i skrzynka firmy trafiłaby na listy spamu
constexpr int WATKI = 2;
constexpr int MAKS_W_KOLEJCE = 30;     // skrótów haseł do policzenia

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
    static const QRegularExpression wzor("^[^\\s\\x00-\\x1f\\x7f@<>\"',;:\\\\()\\[\\]]{1,64}@[a-z0-9.-]{1,180}\\.[a-z]{2,24}$");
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

// Złe hasło albo trwająca przerwa. „czekaj” (sekundy) mówi stronie, żeby zaproponowała nowe hasło
Odpowiedz odmowa(int kod, QString opis, qint64 czekaj)
{
    if (czekaj > 0) opis += " Następna próba za " + Blokada::opisCzasu(czekaj) + ". Możesz też od razu ustawić nowe hasło.";
    Odpowiedz odpowiedz = Odpowiedz::json({{"blad", opis}, {"czekaj", czekaj}});
    odpowiedz.kod = kod;
    return odpowiedz;
}

const char* BAZA_NIE_DZIALA = "Konta chwilowo nie działają. Spróbuj za kilka minut.";
const char* ZAJETY = "Serwer jest teraz zajęty. Spróbuj za chwilę.";
const char* ZA_DUZO_PROB = "Za dużo prób. Spróbuj ponownie za 15 minut.";
const char* ZA_DUZO_ZLYCH = "Za dużo złych haseł do tego konta.";
const char* JUZ_WYSLANE = "Na ten adres poszło już dziś kilka wiadomości. Sprawdź skrzynkę, także spam: link działa całą dobę.";

}  // namespace

Konta::Konta(Baza& baza, Poczta& poczta, const QString& adresStrony, const QString& regulamin, QObject* rodzic)
    : QObject(rodzic)
    , m_baza(baza)
    , m_poczta(poczta)
    , m_adresStrony(adresStrony)
    , m_regulamin(regulamin)
{
    m_watki.setMaxThreadCount(WATKI);
    auto* zegar = new QTimer(this);
    connect(zegar, &QTimer::timeout, this, &Konta::zapomnijStare);
    zegar->start(15 * 60 * 1000);
}

// Wygasłe sesje i linki oraz stare próby logowania (z adresami IP) znikają z pamięci
void Konta::zapomnijStare()
{
    const QDateTime teraz = QDateTime::currentDateTimeUtc();
    m_sesje.removeIf([&](const auto& sesja) { return sesja->wygasa < teraz || sesja->koniec < teraz; });
    m_kody.removeIf([&](const auto& kod) { return kod->wygasa < teraz; });
    m_proby.removeIf([&](const auto& proby) { return proby->kiedy.isEmpty() || proby->kiedy.last() < teraz.addSecs(-proby->sekundy); });
    m_blokada.zapomnijStare();
}

// ------------------------------------------------------------------ hasła, sesje, limity

template <typename Wynik>
void Konta::policzWTle(const std::function<Wynik()>& licz, const Odpowiadanie& odpowiedz,
                       const std::function<void(const Wynik& wynik)>& dalej)
{
    if (m_wKolejce >= MAKS_W_KOLEJCE) {
        odpowiedz(Odpowiedz::blad(503, ZAJETY));
        return;
    }
    ++m_wKolejce;
    m_watki.start([this, licz, dalej] {
        const Wynik wynik = licz();
        QMetaObject::invokeMethod(this, [this, wynik, dalej] {   // z powrotem w głównym wątku
            --m_wKolejce;
            dalej(wynik);
        }, Qt::QueuedConnection);
    });
}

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

QString Konta::bladHasla(const QString& haslo, const QString& email)
{
    if (haslo.size() < NAJKROTSZE_HASLO) return QString("Hasło musi mieć co najmniej %1 znaków.").arg(NAJKROTSZE_HASLO);
    if (haslo.size() > 200) return "Hasło jest za długie.";
    // Hasła, od których zaczyna każdy zgadujący: kilka powtórzonych znaków, 1234567890, popularne słowo z cyframi, własny e-mail
    static const QStringList popularne{"haslo", "hasło", "mojehaslo", "tajnehaslo", "password", "qwerty", "qwertyuiop", "qwertyuiopasdfghjkl",
                                       "asdfghjkl", "zaqwsx", "zaqwsxcde", "qazwsx", "qazwsxedc", "qwerqwer", "iloveyou", "kochamcie",
                                       "polska", "letmein", "welcome", "admin", "administrator", "narty", "snowboard", "zakopane"};
    static const QRegularExpression nieLitery("[^\\p{L}]");
    const QString male = haslo.toLower(), litery = QString(male).remove(nieLitery);
    int poKolei = 0;
    for (qsizetype i = 1; i < male.size(); ++i) poKolei += qAbs(male[i].unicode() - male[i - 1].unicode()) == 1 ? 1 : 0;
    const bool latwe = QSet<QChar>(male.begin(), male.end()).size() < 5 || poKolei >= male.size() - 3 || popularne.contains(litery)
                       || male == email || litery == email.section('@', 0, 0).remove(nieLitery);
    return latwe ? "To hasło łatwo zgadnąć. Wymyśl inne, na przykład kilka przypadkowych słów." : QString();
}

Konta::Sesja Konta::zalogowany(const Zapytanie& zapytanie)
{
    const auto sesja = m_sesje.find(zapytanie.ciastko("sesja"));
    if (!zapytanie.bezpieczne || sesja == m_sesje.end()) {
        return {};
    }
    const QDateTime teraz = QDateTime::currentDateTimeUtc();
    if (sesja->wygasa < teraz || sesja->koniec < teraz) {
        m_sesje.erase(sesja);
        return {};
    }
    sesja->wygasa = teraz.addSecs(SESJA_GODZIN * 3600);
    return *sesja;
}

Odpowiedz Konta::nowaSesja(const QString& idKonta, const QString& email)
{
    const QByteArray numer = losowyNumer();
    const QDateTime teraz = QDateTime::currentDateTimeUtc();
    m_sesje.insert(numer, {idKonta, email, teraz.addSecs(SESJA_GODZIN * 3600), teraz.addDays(SESJA_DNI)});
    Odpowiedz odpowiedz = Odpowiedz::json({{"zalogowano", true}});
    // Bez daty ważności: ciastko znika z zamknięciem przeglądarki
    odpowiedz.naglowki.emplaceBack("Set-Cookie", "sesja=" + numer + "; Path=/; HttpOnly; SameSite=Strict"
                                                 + (m_adresStrony.startsWith("https://") ? "; Secure" : ""));
    return odpowiedz;
}

void Konta::zakonczSesje(const QString& idKonta)
{
    m_sesje.removeIf([&](const auto& sesja) { return sesja->idKonta == idKonta; });
    m_kody.removeIf([&](const auto& kod) { return kod->idKonta == idKonta; });
}

bool Konta::wolnoProbowac(const QString& klucz, int ile, int sekundy)
{
    const QDateTime teraz = QDateTime::currentDateTimeUtc();
    Proby& proby = m_proby[klucz];
    proby.sekundy = sekundy;
    proby.kiedy.removeIf([&](const QDateTime& proba) { return proba < teraz.addSecs(-sekundy); });
    if (proby.kiedy.size() >= ile) return false;
    proby.kiedy.append(teraz);
    return true;
}

bool Konta::wolnoPisac(const QString& rodzaj, const QString& email, const QString& adres)
{
    return !m_poczta.wysyla()   // wersja pokazowa: wiadomości tylko w pliku
           || (wolnoProbowac("wiadomości z " + adres, WIADOMOSCI_Z_KOMPUTERA, DOBA)
               && wolnoProbowac(rodzaj + ' ' + email, WIADOMOSCI_NA_ADRES, DOBA)
               // Zmiany hasła ten limit nie obejmuje: obcy, który go wyczerpie, nie zabierze klientom drogi do konta
               && (rodzaj != "potwierdzenie" || wolnoProbowac("wiadomości", WIADOMOSCI_RAZEM, DOBA)));
}

void Konta::wyslijLink(const QString& idKonta, const QString& email, bool noweHaslo)
{
    const QByteArray numer = losowyNumer();
    m_kody.insert(numer, {idKonta, email, noweHaslo, QDateTime::currentDateTimeUtc().addSecs(noweHaslo ? DOBA : 2 * DOBA)});
    // Kod za znakiem # – przeglądarka nie wysyła tej części adresu, więc nie zostaje w żadnych dziennikach
    const QString link = m_adresStrony + (noweHaslo ? "/konto/nowe-haslo#" : "/konto/potwierdz#") + QString::fromLatin1(numer);
    if (noweHaslo) {
        m_poczta.wyslij(email, "Nowe hasło do konta",
                        "Dzień dobry,\n\naby ustawić nowe hasło, otwórz ten link (działa przez dobę):\n" + link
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
                         "rezerwacje(*),"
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
        if (!plik) {
            odpowiedz(Odpowiedz::json({{"konto", wynik.wiersze.first()}}));
            return;
        }
        // Osobno, bo starsza baza nie ma tej tabeli
        m_baza.pobierz("klucze_dostepu?select=nazwa,utworzono,uzyto&konto=eq." + sesja.idKonta,
                       [konto = wynik.wiersze.first().toObject(), odpowiedz](const Baza::Wynik& klucze) {
            QJsonObject wszystko = konto;
            wszystko["klucze_dostepu"] = klucze.wiersze;
            Odpowiedz dane = Odpowiedz::json({{"konto", wszystko}});
            dane.naglowki.emplaceBack("Content-Disposition", "attachment; filename=\"moje-dane.json\"");
            odpowiedz(dane);
        });
    });
}

void Konta::zaloz(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString email = adresEmail(dane), haslo = dane["haslo"].toString();
    QJsonObject wiersz;
    QString blad = odczytajDane(dane, wiersz);
    if (email.isEmpty()) blad = "Podaj poprawny adres e-mail.";
    if (blad.isEmpty()) blad = bladHasla(haslo, email);
    if (blad.isEmpty() && !dane["zgoda"].toBool()) blad = "Żeby założyć konto, zaakceptuj regulamin.";
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    if (!wolnoProbowac("zakładanie " + zapytanie.adres, 10)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    if (!wolnoPisac("potwierdzenie", email, zapytanie.adres)) {   // tak samo, gdy konto jest i gdy go nie ma
        odpowiedz(Odpowiedz::blad(429, JUZ_WYSLANE));
        return;
    }
    wiersz["email"] = email;
    wiersz["regulamin"] = m_regulamin;
    wiersz["potwierdzone"] = !m_poczta.wysyla();   // bez poczty nie ma jak potwierdzić adresu
    policzWTle<QString>([haslo] { return skrotHasla(haslo); }, odpowiedz, [this, wiersz, email, odpowiedz](const QString& skrot) {
        QJsonObject konto = wiersz;
        konto["haslo"] = skrot;
        m_baza.dodaj("konta", konto, [this, email, odpowiedz](const Baza::Wynik& wynik) {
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
                odpowiedz(nowaSesja(wynik.wiersze.first()["id"].toString(), email));
            }
        });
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
    if (email.isEmpty()) {
        odpowiedz(Odpowiedz::blad(403, "Zły adres e-mail albo hasło."));
        return;
    }
    if (!wolnoProbowac("logowanie " + zapytanie.adres, 40)) {
        odpowiedz(Odpowiedz::blad(429, ZA_DUZO_PROB));
        return;
    }
    if (const qint64 czekaj = m_blokada.proba(email); czekaj > 0) {
        odpowiedz(odmowa(429, ZA_DUZO_ZLYCH, czekaj));
        return;
    }
    const Odpowiadanie poAwarii = [this, email, odpowiedz](const Odpowiedz& awaria) {
        m_blokada.oddaj(email);
        odpowiedz(awaria);
    };
    m_baza.pobierz("konta?select=id,haslo,potwierdzone&email=eq." + Baza::zakodowany(email),
                   [this, email, haslo, adres = zapytanie.adres, poAwarii, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            poAwarii(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        const QJsonObject konto = wynik.wiersze.first().toObject();   // puste = nie ma takiego
        const QString id = konto["id"].toString(), skrot = konto["haslo"].toString();
        policzWTle<bool>([haslo, skrot] { return pasujeHaslo(haslo, skrot); }, poAwarii,
                         [this, konto, id, email, adres, odpowiedz](bool pasuje) {
            if (!pasuje) {
                odpowiedz(odmowa(403, "Zły adres e-mail albo hasło.", m_blokada.ileCzekac(email)));
                return;
            }
            m_blokada.zdejmij(email);
            if (!konto["potwierdzone"].toBool()) {
                const bool nowyLink = wolnoPisac("potwierdzenie", email, adres);
                if (nowyLink) wyslijLink(id, email, false);
                odpowiedz(Odpowiedz::blad(403, "Najpierw potwierdź adres e-mail. "
                                                   + (nowyLink ? "Wysłaliśmy nowy link na " + email + "." : QString(JUZ_WYSLANE))));
            } else {
                m_baza.zmien("konta?id=eq." + id, {{"logowanie", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}},
                             [](const Baza::Wynik&) {});
                odpowiedz(nowaSesja(id, email));
            }
        });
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
    if (const qint64 czekaj = m_blokada.proba(sesja.email); czekaj > 0) {
        odpowiedz(odmowa(429, ZA_DUZO_ZLYCH, czekaj));
        return;
    }
    const Odpowiadanie poAwarii = [this, sesja, odpowiedz](const Odpowiedz& awaria) {
        m_blokada.oddaj(sesja.email);
        odpowiedz(awaria);
    };
    m_baza.pobierz("konta?select=haslo&id=eq." + sesja.idKonta, [this, haslo, sesja, poAwarii, odpowiedz, dalej](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            poAwarii(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
            return;
        }
        const QString skrot = wynik.wiersze.first()["haslo"].toString();
        policzWTle<bool>([haslo, skrot] { return pasujeHaslo(haslo, skrot); }, poAwarii, [this, sesja, odpowiedz, dalej](bool pasuje) {
            if (pasuje) {
                m_blokada.zdejmij(sesja.email);
                dalej(sesja);
            } else {
                odpowiedz(odmowa(403, "Złe hasło.", m_blokada.ileCzekac(sesja.email)));
            }
        });
    });
}

void Konta::zmienHaslo(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const QString nowe = dane["nowe"].toString(), blad = bladHasla(nowe, zalogowany(zapytanie).email);
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    sprawdzHaslo(dane["haslo"].toString().left(200), zapytanie, odpowiedz, [this, nowe, odpowiedz](const Sesja& sesja) {
        policzWTle<QString>([nowe] { return skrotHasla(nowe); }, odpowiedz, [this, sesja, odpowiedz](const QString& skrot) {
            m_baza.zmien("konta?id=eq." + sesja.idKonta, {{"haslo", skrot}}, [this, sesja, odpowiedz](const Baza::Wynik& wynik) {
                if (!wynik.ok) {
                    odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
                    return;
                }
                zakonczSesje(sesja.idKonta);
                odpowiedz(nowaSesja(sesja.idKonta, sesja.email));
            });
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
    if (!wolnoPisac("nowe hasło", email, zapytanie.adres)) {
        odpowiedz(Odpowiedz::blad(429, JUZ_WYSLANE));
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
    const Kod kod = m_kody.value(dane["kod"].toString().toLatin1());
    const QString nowe = dane["nowe"].toString(), blad = bladHasla(nowe, kod.email);
    if (kod.idKonta.isEmpty() || !kod.noweHaslo || kod.wygasa < QDateTime::currentDateTimeUtc()) {
        odpowiedz(Odpowiedz::blad(400, "Ten link jest nieważny. Poproś o nowy."));
        return;
    }
    if (!blad.isEmpty()) {
        odpowiedz(Odpowiedz::blad(400, blad));
        return;
    }
    // Link przyszedł na ten adres, więc adres jest przy okazji potwierdzony
    policzWTle<QString>([nowe] { return skrotHasla(nowe); }, odpowiedz, [this, kod, odpowiedz](const QString& skrot) {
        m_baza.zmien("konta?id=eq." + kod.idKonta, {{"haslo", skrot}, {"potwierdzone", true}},
                     [this, kod, odpowiedz](const Baza::Wynik& wynik) {
            if (!wynik.ok) {
                odpowiedz(Odpowiedz::blad(503, BAZA_NIE_DZIALA));
                return;
            }
            zakonczSesje(kod.idKonta);
            m_blokada.zdejmij(kod.email);
            m_proby.remove("nowe hasło " + kod.email);
            // Klucz dostępu mógł dodać ktoś, kto poznał stare hasło
            m_baza.usun("klucze_dostepu?konto=eq." + kod.idKonta, [](const Baza::Wynik&) {});
            odpowiedz(Odpowiedz::json({{"zmieniono", true}}));
        });
    });
}

void Konta::usun(const QJsonObject& dane, const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    sprawdzHaslo(dane["haslo"].toString().left(200), zapytanie, odpowiedz, [this, odpowiedz](const Sesja& sesja) {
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
