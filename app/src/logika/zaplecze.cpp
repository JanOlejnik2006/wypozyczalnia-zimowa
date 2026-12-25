#include "logika/zaplecze.h"

#include <algorithm>
#include <cmath>

#include "dane/repozytorium.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

QString kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

QString czyste(QString tekst)
{
    return tekst.replace(';', ',').simplified();
}

}  // namespace

Zaplecze::Zaplecze(const Wypozyczalnia& wypozyczalnia, Repozytorium& repozytorium)
    : m_wypozyczalnia(wypozyczalnia), m_repozytorium(repozytorium)
{
}

bool Zaplecze::wczytaj(QString* blad)
{
    std::vector<QStringList> odlozone, serwis, kasy, notatka;
    std::vector<Pracownik> pracownicy;
    // Bez pracowników nie da się zalogować i mówi o tym logowanie, a testy i serwer strony ich nie potrzebują
    m_repozytorium.wczytajPracownikow(pracownicy);
    if (!m_repozytorium.wczytajTabele(Tabela::Odlozone, odlozone, blad) || !m_repozytorium.wczytajTabele(Tabela::Serwis, serwis, blad)
        || !m_repozytorium.wczytajTabele(Tabela::Zamkniecia, kasy, blad) || !m_repozytorium.wczytajTabele(Tabela::Notatka, notatka, blad)) {
        return false;
    }
    m_pracownicy = std::move(pracownicy);
    m_odlozone.clear();
    for (const QStringList& w : odlozone) m_odlozone.insert(w[0], w[1]);
    m_serwis.clear();
    for (const QStringList& w : serwis) m_serwis.push_back({QDate::fromString(w[0], Qt::ISODate), w[1], w[2], w[3], w[4]});
    m_zamkniecia.clear();
    for (const QStringList& w : kasy) {   // w[4] to suma – jest w pliku tylko do czytania
        m_zamkniecia.push_back({QDateTime::fromString(w[0], Qt::ISODate), w[1].toDouble(), w[2].toDouble(), w[3].toDouble(), w[5].toDouble(), w[6]});
    }
    m_notatka = {};
    QStringList linie;
    for (const QStringList& w : notatka) {
        m_notatka.czas = QDateTime::fromString(w[0], Qt::ISODate);
        m_notatka.pracownik = w[1];
        linie << w[2];
    }
    m_notatka.tekst = linie.join('\n');
    return true;
}

// ------------------------------------------------------------------ odłożone do rezerwacji

bool Zaplecze::zapiszOdlozone(const QMap<QString, QString>& nowe, QString* blad)
{
    std::vector<QStringList> wiersze;
    for (auto w = nowe.cbegin(); w != nowe.cend(); ++w) wiersze.push_back({w.key(), w.value()});
    if (!m_repozytorium.zapiszTabele(Tabela::Odlozone, wiersze, blad)) {
        return false;
    }
    m_odlozone = nowe;
    return true;
}

bool Zaplecze::odloz(const QString& uid, const QString& idRezerwacji, QString* blad)
{
    const QString zajete = dlaKogo(uid);
    if (!zajete.isEmpty() && zajete != idRezerwacji) {
        if (blad) *blad = "ta sztuka jest już odłożona dla rezerwacji " + zajete;
        return false;
    }
    if (!m_wypozyczalnia.sprzetDoWypozyczenia(uid, blad)) {
        return false;
    }
    QMap<QString, QString> nowe = m_odlozone;
    nowe.insert(uid, idRezerwacji);
    return zapiszOdlozone(nowe, blad);
}

bool Zaplecze::zdejmij(const QStringList& uidy, QString* blad)
{
    QMap<QString, QString> nowe = m_odlozone;
    for (const QString& uid : uidy) nowe.remove(uid);
    return nowe.size() == m_odlozone.size() || zapiszOdlozone(nowe, blad);
}

QString Zaplecze::dlaKogo(const QString& uid) const
{
    const QString id = m_odlozone.value(uid);
    if (id.isEmpty()) return id;
    const QList<Rezerwacja>& lista = m_wypozyczalnia.rezerwacje();
    const bool czeka = std::any_of(lista.begin(), lista.end(), [&id](const Rezerwacja& r) { return r.id() == id; });
    return czeka ? id : QString();
}

QStringList Zaplecze::odlozone(const QString& idRezerwacji) const
{
    return m_odlozone.keys(idRezerwacji);
}

// ------------------------------------------------------------------ serwis

bool Zaplecze::dodajWpis(const QString& uid, const QString& rodzaj, const QString& opis, QString* blad)
{
    m_serwis.push_back({m_wypozyczalnia.zegar().dzis(), uid, rodzaj, czyste(opis), m_wypozyczalnia.pracownik()});
    std::vector<QStringList> wiersze;
    for (const WpisSerwisu& w : m_serwis) wiersze.push_back({w.data.toString(Qt::ISODate), w.uid, w.rodzaj, w.opis, w.pracownik});
    if (!m_repozytorium.zapiszTabele(Tabela::Serwis, wiersze, blad)) {
        m_serwis.pop_back();
        return false;
    }
    return true;
}

std::vector<Zaplecze::WpisSerwisu> Zaplecze::wpisy(const QString& uid) const
{
    std::vector<WpisSerwisu> wynik;
    std::copy_if(m_serwis.rbegin(), m_serwis.rend(), std::back_inserter(wynik), [&uid](const WpisSerwisu& w) { return w.uid == uid; });
    return wynik;
}

QString Zaplecze::usterka(const QString& uid) const
{
    for (const WpisSerwisu& w : wpisy(uid)) {
        if (w.rodzaj == "usterka") return w.opis;
        if (w.rodzaj == "naprawa") break;
    }
    return {};
}

QMap<QString, int> Zaplecze::doPrzegladu() const
{
    const int co = m_wypozyczalnia.cennik().zasady().przegladCo;
    if (co < 1) return {};
    QMap<QString, QDate> ostatni;
    for (const WpisSerwisu& w : m_serwis) {
        if (w.rodzaj == "przeglad") ostatni.insert(w.uid, w.data);
    }
    QMap<QString, int> razy;
    for (const Wypozyczenie& w : m_wypozyczalnia.wypozyczenia()) {
        if (w.cofniete()) continue;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            const QDate przeglad = ostatni.value(p.uid());
            if (!przeglad.isValid() || w.dataOd() > przeglad) ++razy[p.uid()];
        }
    }
    QMap<QString, int> wynik;
    for (const std::unique_ptr<Sprzet>& s : m_wypozyczalnia.sprzet()) {
        if (s->typ() != "narty" && s->typ() != "snowboard") continue;
        if (s->staraNaklejka() || s->stan() == StanSprzetu::Zgubiony || s->lokalizacja() != m_wypozyczalnia.oddzial()) continue;
        if (razy.value(s->uid()) >= co) wynik.insert(s->uid(), razy.value(s->uid()));
    }
    return wynik;
}

// ------------------------------------------------------------------ kasa

Zaplecze::Kasa Zaplecze::doZamkniecia() const
{
    Kasa kasa;
    kasa.czas = m_wypozyczalnia.zegar().teraz();
    kasa.pracownik = m_wypozyczalnia.pracownik();
    const QDateTime odKiedy = m_zamkniecia.empty() ? QDateTime() : m_zamkniecia.back().czas;
    if (!m_zamkniecia.empty()) kasa.naStart = m_zamkniecia.back().naStart;
    for (const Platnosc& p : m_wypozyczalnia.platnosci()) {
        if (odKiedy.isValid() && p.czas.toSecsSinceEpoch() <= odKiedy.toSecsSinceEpoch()) continue;
        (p.forma == FormaPlatnosci::Karta ? kasa.karta : kasa.gotowka) += p.kwota;
    }
    return kasa;
}

bool Zaplecze::zamknijDzien(double naStart, double jest, QString* blad)
{
    Kasa kasa = doZamkniecia();
    kasa.naStart = naStart;
    kasa.jest = jest;
    m_zamkniecia.push_back(kasa);
    std::vector<QStringList> wiersze;
    for (const Kasa& k : m_zamkniecia) {
        wiersze.push_back({k.czas.toString(Qt::ISODate), kwota(k.naStart), kwota(k.gotowka), kwota(k.karta), kwota(k.powinno()), kwota(k.jest), k.pracownik});
    }
    if (!m_repozytorium.zapiszTabele(Tabela::Zamkniecia, wiersze, blad)) {
        m_zamkniecia.pop_back();
        return false;
    }
    return true;
}

const std::vector<Zaplecze::Kasa>& Zaplecze::zamkniecia() const
{
    return m_zamkniecia;
}

// ------------------------------------------------------------------ notatka

const Zaplecze::Notatka& Zaplecze::notatka() const
{
    return m_notatka;
}

bool Zaplecze::ustawNotatke(const QString& tekst, QString* blad)
{
    Notatka nowa{m_wypozyczalnia.zegar().teraz(), m_wypozyczalnia.pracownik(), QString()};
    std::vector<QStringList> wiersze;
    QStringList linie;
    for (const QString& linia : tekst.trimmed().split('\n')) {
        linie << czyste(linia);
        if (!tekst.trimmed().isEmpty()) wiersze.push_back({nowa.czas.toString(Qt::ISODate), nowa.pracownik, linie.last()});
    }
    if (!m_repozytorium.zapiszTabele(Tabela::Notatka, wiersze, blad)) {
        return false;
    }
    nowa.tekst = linie.join('\n');
    m_notatka = nowa;
    return true;
}

// ------------------------------------------------------------------ pracownicy

const std::vector<Pracownik>& Zaplecze::pracownicy() const
{
    return m_pracownicy;
}

bool Zaplecze::zmienPracownikow(const std::vector<Pracownik>& nowi, QString* blad)
{
    const auto szef = [](const Pracownik& p) { return p.kierownik(); };
    const auto zalogowany = [this](const Pracownik& p) { return p.login() == m_wypozyczalnia.pracownik(); };
    const auto admin = [](const Pracownik& p) { return p.administrator(); };
    // Konta z uprawnieniami, z całą treścią – kierownik przy administratorze ma je zostawić bez zmian
    const auto wyzsze = [](const std::vector<Pracownik>& lista) {
        QMap<QString, QStringList> wynik;
        for (const Pracownik& p : lista) {
            if (p.kierownik()) wynik.insert(p.login(), {Pracownik::nazwaRoli(p.rola()), p.imie(), p.nazwisko(), p.skrotPin()});
        }
        return wynik;
    };
    QString problem;
    if (!kierownik()) {
        problem = "listę pracowników zmienia tylko kierownik";
    } else if (nowi.empty()) {
        problem = "na liście musi zostać choć jeden pracownik";
    } else if (!pelneUprawnienia() && wyzsze(nowi) != wyzsze(m_pracownicy)) {
        problem = "konta kierowników i administratorów zmienia tylko administrator";
    } else if (std::any_of(m_pracownicy.begin(), m_pracownicy.end(), admin) && std::none_of(nowi.begin(), nowi.end(), admin)) {
        problem = "na liście musi zostać choć jeden administrator";
    } else if (std::none_of(nowi.begin(), nowi.end(), szef)) {
        problem = "na liście musi zostać choć jeden kierownik";
    } else if (std::any_of(nowi.begin(), nowi.end(), [](const Pracownik& p) { return p.kierownik() && !p.maPin(); })) {
        problem = "kierownikiem może być tylko ktoś, kto ustawił już swój PIN";
    } else if (std::none_of(nowi.begin(), nowi.end(), zalogowany)) {
        problem = "nie można usunąć osoby, która jest teraz zalogowana";
    }
    if (!problem.isEmpty()) {
        if (blad) *blad = problem;
        return false;
    }
    return zapiszPracownikow(nowi, blad);
}

bool Zaplecze::ustawKierownika(const Pracownik& osoba, QString* blad)
{
    if (jestKierownik() || !osoba.kierownik() || !osoba.maPin()) {
        if (blad) *blad = "listę pracowników zmienia tylko kierownik";
        return false;
    }
    std::vector<Pracownik> nowi = m_pracownicy;
    const auto znany = std::find_if(nowi.begin(), nowi.end(), [&](const Pracownik& p) { return p.login() == osoba.login(); });
    if (znany == nowi.end()) nowi.push_back(osoba);
    else *znany = osoba;
    return zapiszPracownikow(nowi, blad);
}

bool Zaplecze::ustawPin(const QString& login, const QString& dotychczasowy, const QString& nowy, QString* blad)
{
    std::vector<Pracownik> nowi = m_pracownicy;
    const auto kto = std::find_if(nowi.begin(), nowi.end(), [&](const Pracownik& p) { return p.login() == login; });
    QString problem;
    if (kto == nowi.end()) problem = "Nie ma takiego pracownika.";
    else if (kto->maPin() && !kto->pinPoprawny(dotychczasowy)) problem = "Obecny PIN jest niepoprawny.";
    else problem = Pracownik::problemPinu(nowy);
    if (!problem.isEmpty()) {
        if (blad) *blad = problem;
        return false;
    }
    *kto = Pracownik(login, kto->imie(), kto->nazwisko(), Pracownik::skrot(login, nowy), kto->rola());
    return zapiszPracownikow(nowi, blad);
}

bool Zaplecze::zapiszPracownikow(const std::vector<Pracownik>& nowi, QString* blad)
{
    if (!m_repozytorium.zapiszPracownikow(nowi, blad)) {
        return false;
    }
    m_pracownicy = nowi;
    return true;
}

bool Zaplecze::kierownik() const
{
    return std::any_of(m_pracownicy.begin(), m_pracownicy.end(),
                       [this](const Pracownik& p) { return p.kierownik() && p.login() == m_wypozyczalnia.pracownik(); });
}

bool Zaplecze::pelneUprawnienia() const
{
    bool jestAdministrator = false;
    for (const Pracownik& p : m_pracownicy) {
        if (p.administrator() && p.login() == m_wypozyczalnia.pracownik()) return true;
        jestAdministrator = jestAdministrator || p.administrator();
    }
    return !jestAdministrator && kierownik();
}

bool Zaplecze::jestKierownik() const
{
    return std::any_of(m_pracownicy.begin(), m_pracownicy.end(), [](const Pracownik& p) { return p.kierownik(); });
}

QString Zaplecze::nazwaPracownika(const QString& login) const
{
    for (const Pracownik& p : m_pracownicy) {
        if (p.login() == login) return p.pelneNazwisko();
    }
    return login;
}

// ------------------------------------------------------------------ oddział

Oddzial Zaplecze::oddzial() const
{
    std::vector<Oddzial> wszystkie;
    m_repozytorium.wczytajOddzialy(wszystkie);
    for (const Oddzial& o : wszystkie) {
        if (o.id() == m_wypozyczalnia.oddzial()) return o;
    }
    return Oddzial(m_wypozyczalnia.oddzial(), QString());
}

bool Zaplecze::zmienOddzial(const Oddzial& oddzial, QString* blad)
{
    std::vector<Oddzial> wszystkie;
    if (!m_repozytorium.wczytajOddzialy(wszystkie, blad)) {   // z niepełną listą zapis skasowałby pozostałe oddziały
        return false;
    }
    const auto stary = std::find_if(wszystkie.begin(), wszystkie.end(), [&oddzial](const Oddzial& o) { return o.id() == oddzial.id(); });
    if (stary == wszystkie.end()) wszystkie.push_back(oddzial);
    else *stary = oddzial;
    return m_repozytorium.zapiszOddzialy(wszystkie, blad);
}
