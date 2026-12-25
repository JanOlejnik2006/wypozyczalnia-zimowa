#include "stany.h"

#include <QTimeZone>
#include <algorithm>
#include <memory>
#include <utility>

#include "baza.h"
#include "dane/repozytorium.h"
#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"

namespace {

QJsonObject opisCennika(const Cennik& cennik)
{
    QJsonObject wynik;
    const QStringList typy = cennik.typy();
    for (const QString& typ : typy) {
        const Cennik::Stawka s = cennik.stawka(typ);
        wynik[typ] = QJsonObject{{"godzina", s.cenaGodzina}, {"dzien", s.cenaDzien}, {"weekend", s.cenaWeekend},
                                 {"tydzien", s.cenaTydzien}, {"kaucja", s.kaucja}, {"spoznienie", s.karaDzien},
                                 {"uszkodzenie", s.karaUszkodzenie}, {"zgubienie", s.karaZgubienie}};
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

// Godziny jednego dnia: ["8:00","18:00"] albo null = zamknięte
QJsonValue opisDnia(const Oddzial::Godziny& godziny)
{
    if (!godziny.otwarte()) return {};
    return QJsonArray{godziny.otwarcie.toString("H:mm"), godziny.zamkniecie.toString("H:mm")};
}

QDateTime terazWPolsce()
{
    static const QTimeZone polska("Europe/Warsaw");
    return polska.isValid() ? QDateTime::currentDateTimeUtc().toTimeZone(polska) : QDateTime::currentDateTime();
}

}  // namespace

QDate Stany::dzis()
{
    return terazWPolsce().date();
}

bool Stany::Koszyk::zJson(const QJsonObject& dane, Koszyk& koszyk)
{
    koszyk.oddzial = dane["oddzial"].toString();
    koszyk.od = QDate::fromString(dane["od"].toString(), Qt::ISODate);
    koszyk.dni = dane["dni"].toInt();
    koszyk.godzina = QTime::fromString(dane["godzina"].toString(), "HH:mm");
    return koszyk.od >= dzis() && koszyk.od <= dzis().addDays(MAKS_NAPRZOD) && koszyk.dni >= 1
        && koszyk.dni <= MAKS_DNI && Rezerwacja::pozycjeZJson(dane["pozycje"], koszyk.pozycje)
        && koszyk.pozycje.size() <= MAKS_RZECZY;
}

Stany::Stany(Baza& baza, Repozytorium& pliki, QObject* rodzic)
    : QObject(rodzic)
    , m_baza(baza)
    , m_pliki(pliki)
{
}

void Stany::ustawWaznosc(int ms)
{
    m_waznoscMs = ms;
}

bool Stany::wczytajPliki(QString* blad)
{
    // Polimorfizm: Repozytorium& – strona nie wie, że dane są w plikach tekstowych
    Cennik cennik;
    std::vector<Oddzial> informacje;
    if (!m_pliki.wczytajCennik(cennik, blad) || !m_pliki.wczytajOddzialy(informacje, blad)) {
        return false;
    }
    m_cennik = cennik;
    m_informacje = std::move(informacje);
    return true;
}

// ------------------------------------------------------------------ dane z bazy

void Stany::odswiez(bool nowe, const Gotowe& gotowe)
{
    if (!nowe && m_aktualne && m_pobrano.msecsTo(QDateTime::currentDateTimeUtc()) < m_waznoscMs) {
        gotowe(true);
        return;
    }
    if (nowe && m_pobieranie) {   // trwające pobranie mogło zacząć się przed ostatnią zmianą
        m_czekajacy.append([this, gotowe](bool) { odswiez(true, gotowe); });
        return;
    }
    m_czekajacy.append(gotowe);
    if (!m_pobieranie) {
        pobierz();
    }
}

void Stany::pobierz()
{
    m_pobieranie = true;
    QString blad;
    if (!wczytajPliki(&blad)) {
        qWarning("Dane: %s", qPrintable(blad));
    }

    // Cztery zapytania naraz; liczymy, gdy przyjdą wszystkie
    struct Zebrane {
        int czeka = 4;
        bool ok = true;
        QJsonArray oddzialy, sprzet, wypozyczone, rezerwacje;
    };
    const auto zebrane = std::make_shared<Zebrane>();
    const auto odbior = [this, zebrane](QJsonArray Zebrane::*cel) {
        return [this, zebrane, cel](const Baza::Wynik& wynik) {
            (*zebrane).*cel = wynik.wiersze;
            // Baza bez tabeli rezerwacji albo klucz bez dostępu do niej: strona działa, tylko nie ma kont.
            // Każdy inny błąd to błąd – bez listy rezerwacji wolnych sztuk wyszłoby za dużo.
            const bool bezKont = cel == &Zebrane::rezerwacje && (wynik.kod == 401 || wynik.kod == 403 || wynik.kod == 404);
            if (cel == &Zebrane::rezerwacje && (wynik.ok || bezKont)) m_konta = wynik.ok;
            zebrane->ok = zebrane->ok && (wynik.ok || bezKont);
            if (--zebrane->czeka > 0) return;
            if (zebrane->ok) {
                m_oddzialy = zebrane->oddzialy;
                przelicz(zebrane->sprzet, zebrane->wypozyczone, zebrane->rezerwacje);
                m_pobrano = QDateTime::currentDateTimeUtc();
            }
            m_pobieranie = false;
            m_aktualne = zebrane->ok;
            const QList<Gotowe> czekajacy = std::exchange(m_czekajacy, {});
            for (const Gotowe& gotowe : czekajacy) gotowe(m_aktualne);
        };
    };
    m_baza.pobierz("oddzialy?select=id,nazwa,adres&order=nazwa", odbior(&Zebrane::oddzialy));
    m_baza.pobierzWszystko("sprzet?select=uid,typ,nazwa,cechy,lokalizacja,stan&stan=not.in.(uszkodzony,zgubiony)&order=uid",
                           odbior(&Zebrane::sprzet));
    m_baza.pobierzWszystko("pozycje_wypozyczenia?select=uid,wypozyczenia!inner(data_do)&data_zwrotu=is.null&order=uid",
                           odbior(&Zebrane::wypozyczone));
    m_baza.pobierzWszystko("rezerwacje?select=id,konto,oddzial,data_od,data_do,pozycje,status&status=eq.nowa&data_od=gte."
                               + dzis().toString(Qt::ISODate) + "&order=id",
                           odbior(&Zebrane::rezerwacje));
}

void Stany::przelicz(const QJsonArray& sprzet, const QJsonArray& wypozyczone, const QJsonArray& rezerwacje)
{
    QHash<QString, QDate> terminy;   // UID wypożyczonej sztuki → kiedy ma wrócić
    for (const QJsonValue& pozycja : wypozyczone) {
        const QDateTime termin = QDateTime::fromString(pozycja["wypozyczenia"]["data_do"].toString(), Qt::ISODate);
        terminy.insert(pozycja["uid"].toString(), termin.toTimeZone(terazWPolsce().timeZone()).date());
    }

    m_sztuki.clear();
    for (const QJsonValue& sztuka : sprzet) {
        const QJsonValue cechy = sztuka["cechy"];
        const QJsonValue rozmiar = cechy["rozmiar"].isUndefined() ? cechy["dlugosc"] : cechy["rozmiar"];
        Sztuki& s = m_sztuki[{sztuka["lokalizacja"].toString(),
                              Rezerwacja::rodzaj(sztuka["typ"].toString(), sztuka["nazwa"].toString()),
                              rozmiar.toVariant().toString()}];
        const QDate termin = terminy.value(sztuka["uid"].toString());
        if (sztuka["stan"].toString() == "dostepny") {
            ++s.wolne;
        } else if (sztuka["stan"].toString() == "wypozyczony" && termin >= dzis()) {
            s.wracaja.append(termin);
        }
    }

    m_rezerwacje.clear();
    for (const QJsonValue& wiersz : rezerwacje) {
        Rezerwacja rezerwacja;
        if (!Rezerwacja::zJson(wiersz.toObject(), rezerwacja)) continue;
        m_rezerwacje.append(rezerwacja);
        for (const Rezerwacja::Pozycja& p : rezerwacja.pozycje()) {
            m_sztuki[{rezerwacja.oddzial(), p.rodzaj, p.rozmiar}].zajete.append(rezerwacja);
        }
    }
}

// ------------------------------------------------------------------ ile jest wolnych

int Stany::wolne(const Sztuki& sztuki, const QDate& od, const QDate& doDnia)
{
    // Sztuki są wymienne, więc wystarczy znaleźć dzień, w którym zajętych jest najwięcej.
    // Dzień zwrotu liczy się jako zajęty – sprzęt może wrócić dopiero wieczorem.
    int najwiecej = 0;
    for (QDate dzien = od; dzien <= doDnia; dzien = dzien.addDays(1)) {
        const auto zajete = std::count_if(sztuki.wracaja.begin(), sztuki.wracaja.end(),
                                          [dzien](const QDate& termin) { return termin >= dzien; })
                          + std::count_if(sztuki.zajete.begin(), sztuki.zajete.end(),
                                          [dzien](const Rezerwacja& r) { return r.dataOd() <= dzien && r.dataDo() >= dzien; });
        najwiecej = std::max(najwiecej, int(zajete));
    }
    return std::max(0, sztuki.wolne + int(sztuki.wracaja.size()) - najwiecej);
}

int Stany::wolne(const QString& oddzial, const Rezerwacja::Pozycja& pozycja, const QDate& od, const QDate& doDnia) const
{
    return wolne(m_sztuki.value({oddzial, pozycja.rodzaj, pozycja.rozmiar}), od, doDnia);
}

QStringList Stany::brakuje(const Koszyk& koszyk) const
{
    QStringList braki;
    for (qsizetype i = 0; i < koszyk.pozycje.size(); ++i) {
        const Rezerwacja::Pozycja& p = koszyk.pozycje[i];
        // Druga taka sama rzecz potrzebuje drugiej wolnej sztuki
        const auto wczesniej = std::count(koszyk.pozycje.begin(), koszyk.pozycje.begin() + i, p);
        if (wolne(koszyk.oddzial, p, koszyk.od, koszyk.zwrot()) <= wczesniej) braki << p.opis();
    }
    return braki;
}

int Stany::aktywneRezerwacje(const QString& idKonta) const
{
    return int(std::count_if(m_rezerwacje.begin(), m_rezerwacje.end(),
                             [&](const Rezerwacja& r) { return r.idKonta() == idKonta; }));
}

const Oddzial* Stany::informacje(const QString& id) const
{
    const auto znaleziony = std::find_if(m_informacje.begin(), m_informacje.end(),
                                         [&](const Oddzial& oddzial) { return oddzial.id() == id; });
    return znaleziony == m_informacje.end() ? nullptr : &*znaleziony;
}

QString Stany::przeszkoda(const Koszyk& koszyk) const
{
    if (opisOddzialu(koszyk.oddzial).isEmpty()) {
        return "Wybierz oddział.";
    }
    const Oddzial* oddzial = informacje(koszyk.oddzial);
    if (oddzial && oddzial->maGodziny()) {
        const Oddzial::Godziny odbior = oddzial->godziny(koszyk.od);
        if (!odbior.otwarte()) return "W dniu odbioru ten oddział jest zamknięty. Wybierz inny dzień.";
        if (koszyk.od == dzis() && terazWPolsce().time() >= odbior.zamkniecie) {
            return "Dziś ten oddział już nie wydaje sprzętu. Wybierz inny dzień.";
        }
        if (koszyk.godzina.isValid() && (koszyk.godzina < odbior.otwarcie || koszyk.godzina >= odbior.zamkniecie)) {
            return "O tej godzinie oddział jest zamknięty. Wybierz inną godzinę odbioru.";
        }
        if (!oddzial->godziny(koszyk.zwrot()).otwarte()) {
            return "W dniu zwrotu ten oddział jest zamknięty. Zmień liczbę dni.";
        }
    }
    const QStringList braki = brakuje(koszyk);
    return braki.isEmpty() ? QString() : "W tym terminie nie ma: " + braki.join(", ") + ".";
}

// ------------------------------------------------------------------ cena

Stany::Wycena Stany::wycen(const Koszyk& koszyk) const
{
    // Cena zależy tylko od typu sprzętu, więc zamiast konkretnych sztuk wystarczą przykładowe
    std::vector<std::unique_ptr<Sprzet>> przyklady;
    std::vector<const Sprzet*> sztuki;
    for (const Rezerwacja::Pozycja& p : koszyk.pozycje) {
        przyklady.push_back(Sprzet::utworz(p.typ(), QString::number(przyklady.size()), p.opis()));
        sztuki.push_back(przyklady.back().get());
    }

    // Polimorfizm: ta sama wycena trzema taryfami, klient dostaje najtańszą
    const CenaDzienna dzienna(m_cennik);
    const CenaWeekendowa weekendowa(m_cennik);
    const CenaTygodniowa tygodniowa(m_cennik);
    Wycena najlepsza;
    for (const StrategiaCeny* strategia : {static_cast<const StrategiaCeny*>(&dzienna),
                                           static_cast<const StrategiaCeny*>(&weekendowa),
                                           static_cast<const StrategiaCeny*>(&tygodniowa)}) {
        if (!strategia->dostepna()) continue;
        const Wypozyczalnia::Wycena w = Wypozyczalnia::wycenZestaw(sztuki, m_cennik, *strategia, koszyk.od, koszyk.dni);
        if (!najlepsza.taryfa.isEmpty() && w.cena >= najlepsza.cena) continue;
        najlepsza = {strategia->klucz(), strategia->nazwa(), {}, w.rabat, w.komplety, w.cena, w.kaucja};
        for (const Sprzet* sztuka : sztuki) najlepsza.ceny << strategia->cena(*sztuka, {koszyk.od, koszyk.dni});
    }
    return najlepsza;
}

// ------------------------------------------------------------------ odpowiedzi

bool Stany::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    if (zapytanie.metoda == "GET" && zapytanie.sciezka == "/api/stany") {
        odswiez(false, [this, zapytanie, odpowiedz](bool) { podajStany(zapytanie, odpowiedz); });
    } else if (zapytanie.metoda == "POST" && zapytanie.sciezka == "/api/wycena") {
        odswiez(false, [this, zapytanie, odpowiedz](bool) { podajWycene(zapytanie, odpowiedz); });
    } else {
        return false;
    }
    return true;
}

QJsonObject Stany::opisOddzialu(const QString& id) const
{
    for (const QJsonValue& zBazy : m_oddzialy) {
        if (zBazy["id"].toString() != id) continue;
        QJsonObject opis = zBazy.toObject();
        if (const Oddzial* oddzial = informacje(id)) {
            opis["telefon"] = oddzial->telefon();
            if (oddzial->maPolozenie()) opis["polozenie"] = QJsonArray{oddzial->szerokosc(), oddzial->dlugosc()};
            if (oddzial->maGodziny()) {
                QJsonArray tydzien;   // od poniedziałku
                for (int dzien = 1; dzien <= 7; ++dzien) tydzien.append(opisDnia(oddzial->godziny(dzien)));
                QJsonObject swieta;   // "12-25" (co rok) albo "2027-03-28"
                for (auto s = oddzial->swieta().cbegin(); s != oddzial->swieta().cend(); ++s) swieta[s.key()] = opisDnia(*s);
                opis["godziny"] = tydzien;
                opis["swieta"] = swieta;
            }
        }
        return opis;
    }
    return {};
}

void Stany::podajStany(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    if (!m_pobrano.isValid()) {
        odpowiedz(Odpowiedz::blad(503, "Baza nie odpowiada."));
        return;
    }
    // Zły albo miniony termin (np. ze starego linku) = od dziś na jeden dzień
    QDate od = QDate::fromString(zapytanie.parametry.queryItemValue("od"), Qt::ISODate);
    if (!od.isValid() || od < dzis() || od > dzis().addDays(MAKS_NAPRZOD)) od = dzis();
    const int dni = std::clamp(zapytanie.parametry.queryItemValue("dni").toInt(), 1, MAKS_DNI);

    QJsonArray sprzet;
    for (auto i = m_sztuki.cbegin(); i != m_sztuki.cend(); ++i) {
        sprzet.append(QJsonObject{{"oddzial", i.key()[0]}, {"rodzaj", i.key()[1]}, {"rozmiar", i.key()[2]},
                                  {"wolne", wolne(i.value(), od, od.addDays(dni))}});
    }
    QJsonArray oddzialy;
    for (const QJsonValue& oddzial : std::as_const(m_oddzialy)) oddzialy.append(opisOddzialu(oddzial["id"].toString()));
    odpowiedz(Odpowiedz::json({
        {"pobrano", m_pobrano.toString(Qt::ISODate)},
        {"aktualne", m_aktualne},
        {"dzis", dzis().toString(Qt::ISODate)},
        {"od", od.toString(Qt::ISODate)},
        {"dni", dni},
        {"oddzialy", oddzialy},
        {"sprzet", sprzet},
        {"cennik", opisCennika(m_cennik)},
        {"komplety", opisKompletow(m_cennik)},
        {"oplaty", QJsonObject{{"zwrot", m_cennik.oplaty().zwrotWInnymOddziale}, {"sprowadzenie", m_cennik.oplaty().zamowienie}}},
        {"konta", m_konta && zapytanie.bezpieczne},
        {"limity", QJsonObject{{"dni", MAKS_DNI}, {"naprzod", MAKS_NAPRZOD}, {"rzeczy", MAKS_RZECZY}}},
    }));
}

void Stany::podajWycene(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    if (!m_pobrano.isValid()) {
        odpowiedz(Odpowiedz::blad(503, "Baza nie odpowiada."));
        return;
    }
    Koszyk koszyk;
    if (!Koszyk::zJson(zapytanie.json(), koszyk)) {
        odpowiedz(Odpowiedz::blad(400, "Wybierz sprzęt i termin."));
        return;
    }
    const Wycena wycena = wycen(koszyk);
    QJsonArray pozycje;
    for (qsizetype i = 0; i < koszyk.pozycje.size(); ++i) {
        pozycje.append(QJsonObject{{"opis", koszyk.pozycje[i].opis()}, {"cena", wycena.ceny[i]}});
    }
    QJsonObject braki;   // oddział → czego w nim nie ma w tym terminie
    for (const QJsonValue& oddzial : std::as_const(m_oddzialy)) {
        Koszyk tutaj = koszyk;
        tutaj.oddzial = oddzial["id"].toString();
        braki[tutaj.oddzial] = QJsonArray::fromStringList(brakuje(tutaj));
    }
    odpowiedz(Odpowiedz::json({
        {"pozycje", pozycje},
        {"taryfa", wycena.nazwaTaryfy},
        {"rabat", wycena.rabat},
        {"komplety", QJsonArray::fromStringList(wycena.komplety)},
        {"cena", wycena.cena},
        {"kaucja", wycena.kaucja},
        {"zwrot", koszyk.zwrot().toString(Qt::ISODate)},
        {"braki", braki},
        {"przeszkoda", przeszkoda(koszyk)},
    }));
}
