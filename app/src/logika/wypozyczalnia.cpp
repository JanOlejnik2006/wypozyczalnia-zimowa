// Wypozyczalnia – wczytanie danych, sprzęt, klienci, wypożyczenie, przedłużenie, zwrot, kary.

#include "logika/wypozyczalnia.h"

#include <algorithm>
#include <cmath>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium.h"
#include "logika/strategia_ceny.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

Wypozyczalnia::Wypozyczalnia(Repozytorium& repozytorium, const Zegar& zegar, const QString& oddzial)
    : m_repozytorium(repozytorium)
    , m_zegar(zegar)
    , m_oddzial(oddzial.trimmed().toUpper())
{
    m_strategie.push_back(std::make_unique<CenaDzienna>(m_cennik));
    m_strategie.push_back(std::make_unique<CenaGodzinowa>(m_cennik));
    m_strategie.push_back(std::make_unique<CenaWeekendowa>(m_cennik));
    m_strategie.push_back(std::make_unique<CenaTygodniowa>(m_cennik));
    m_zaplecze = std::make_unique<Zaplecze>(*this, m_repozytorium);
}

// Destruktor tutaj, bo w nagłówku StrategiaCeny i Zaplecze są tylko zapowiedziane (unique_ptr musi znać pełny typ)
Wypozyczalnia::~Wypozyczalnia() = default;

// ------------------------------------------------------------------ wczytanie

bool Wypozyczalnia::wczytaj(QString* blad)
{
    // Najpierw wszystko do zmiennych tymczasowych – przy błędzie dane w pamięci zostają bez zmian
    std::vector<std::unique_ptr<Sprzet>> sprzet;
    std::vector<Klient> klienci;
    std::vector<Wypozyczenie> wypozyczenia;
    std::vector<Platnosc> platnosci;
    Cennik cennik;

    // Polimorfizm: Repozytorium& – tu nie wiadomo, czy dane są w plikach, czy na serwerze
    if (!m_repozytorium.wczytajCennik(cennik, blad)
        || !m_repozytorium.wczytajSprzet(sprzet, blad)
        || !m_repozytorium.wczytajKlientow(klienci, blad)
        || !m_repozytorium.wczytajWypozyczenia(wypozyczenia, blad)
        || !m_repozytorium.wczytajPlatnosci(platnosci, blad)
        || !m_zaplecze->wczytaj(blad)) {
        return false;
    }

    // Powiązania między plikami: typ w cenniku, klient i sprzęt wypożyczenia istnieją
    QSet<QString> uidy;
    for (const std::unique_ptr<Sprzet>& sztuka : sprzet) {
        if (!cennik.zawiera(sztuka->typ())) {
            if (blad) *blad = "sprzęt " + sztuka->uid() + ": brak typu „" + sztuka->typ() + "” w cenniku";
            return false;
        }
        uidy.insert(sztuka->uid());
    }
    QSet<QString> idKlientow;
    for (const Klient& klient : klienci) {
        idKlientow.insert(klient.id());
    }
    for (const Wypozyczenie& w : wypozyczenia) {
        if (!idKlientow.contains(w.idKlienta())) {
            if (blad) *blad = "wypożyczenie " + w.id() + ": nieznany klient " + w.idKlienta();
            return false;
        }
        const StrategiaCeny* strategia = znajdzStrategie(w.taryfa());
        if (!strategia || strategia->godzinowa() != (w.godziny() > 0)) {
            if (blad) *blad = "wypożyczenie " + w.id() + ": niepoprawna taryfa „" + w.taryfa() + "”";
            return false;
        }
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            if (!uidy.contains(p.uid())) {
                if (blad) *blad = "wypożyczenie " + w.id() + ": nieznany sprzęt " + p.uid();
                return false;
            }
        }
    }

    m_sprzet = std::move(sprzet);
    m_klienci = std::move(klienci);
    m_wypozyczenia = std::move(wypozyczenia);
    m_platnosci = std::move(platnosci);
    m_kroki.clear();
    m_cennik = cennik;   // strategie trzymają referencję do m_cennik, więc widzą nowy cennik
    m_wczytane = true;
    return true;
}

Zaplecze& Wypozyczalnia::zaplecze() const
{
    return *m_zaplecze;
}

bool Wypozyczalnia::zmienCennik(const Cennik& nowy, QString* blad)
{
    if (!moznaDodawac(blad) || !m_repozytorium.zapiszCennik(nowy, blad)) {
        return false;
    }
    m_cennik = nowy;
    return true;
}

// Po nieudanym wczytaniu listy są puste, a zapis to zawsze cały plik – dopisanie jednej osoby
// skasowałoby wszystkich pozostałych
bool Wypozyczalnia::moznaDodawac(QString* blad) const
{
    if (!m_wczytane && blad) {
        *blad = "dane nie zostały wczytane – popraw plik i uruchom program ponownie";
    }
    return m_wczytane;
}

void Wypozyczalnia::ustawPracownika(const QString& login)
{
    m_pracownik = login;
}

QString Wypozyczalnia::pracownik() const
{
    return m_pracownik;
}

QString Wypozyczalnia::oddzial() const
{
    return m_oddzial;
}

const Zegar& Wypozyczalnia::zegar() const
{
    return m_zegar;
}

const Cennik& Wypozyczalnia::cennik() const
{
    return m_cennik;
}

const StrategiaCeny* Wypozyczalnia::znajdzStrategie(const QString& klucz) const
{
    for (const std::unique_ptr<StrategiaCeny>& strategia : m_strategie) {
        if (strategia->klucz() == klucz) {
            return strategia.get();
        }
    }
    return nullptr;
}

const StrategiaCeny& Wypozyczalnia::strategia(const QString& klucz) const
{
    const StrategiaCeny* znaleziona = znajdzStrategie(klucz);
    return znaleziona ? *znaleziona : *m_strategie.front();
}

std::vector<const StrategiaCeny*> Wypozyczalnia::dostepneStrategie() const
{
    std::vector<const StrategiaCeny*> wynik;
    for (const std::unique_ptr<StrategiaCeny>& strategia : m_strategie) {
        if (strategia->dostepna()) {
            wynik.push_back(strategia.get());
        }
    }
    return wynik;
}

// ------------------------------------------------------------------ sprzęt

const std::vector<std::unique_ptr<Sprzet>>& Wypozyczalnia::sprzet() const
{
    return m_sprzet;
}

const Sprzet* Wypozyczalnia::znajdzSprzet(const QString& uid) const
{
    const QString szukany = uid.trimmed().toUpper();
    for (const std::unique_ptr<Sprzet>& sztuka : m_sprzet) {
        if (sztuka->uid() == szukany) {
            return sztuka.get();
        }
    }
    return nullptr;
}

Sprzet* Wypozyczalnia::sprzetDoZmiany(const QString& uid)
{
    return const_cast<Sprzet*>(znajdzSprzet(uid));
}

bool Wypozyczalnia::dodajSprzet(std::unique_ptr<Sprzet> nowy, QString* blad)
{
    if (!nowy) {
        if (blad) *blad = "brak sprzętu do dodania";
        return false;
    }
    if (!moznaDodawac(blad)) {
        return false;
    }
    if (znajdzSprzet(nowy->uid())) {
        if (blad) *blad = "sprzęt z UID " + nowy->uid() + " już jest";
        return false;
    }
    if (!sprawdzSprzet(*nowy, blad)) {
        return false;
    }
    if (nowy->oddzial().isEmpty()) {
        nowy->ustawOddzial(m_oddzial);
    }
    if (nowy->lokalizacja().isEmpty()) {
        nowy->ustawLokalizacje(m_oddzial);
    }
    if (nowy->oddzial().isEmpty() || nowy->lokalizacja().isEmpty()) {
        if (blad) *blad = "brak oddziału – wpisz go w config.txt";
        return false;
    }

    const QString uid = nowy->uid();
    m_sprzet.push_back(std::move(nowy));
    if (!m_repozytorium.zapiszSprzet(m_sprzet, blad)) {
        m_sprzet.pop_back();
        return false;
    }
    zglos("nowy_sprzet", uid, {uid});
    return true;
}

bool Wypozyczalnia::zmienStan(const QString& uid, StanSprzetu stan, QString* blad)
{
    Sprzet* sztuka = sprzetDoZmiany(uid);
    if (!sztuka) {
        if (blad) *blad = "nieznany sprzęt " + uid;
        return false;
    }
    if (sztuka->stan() == stan) {
        return true;
    }
    if (sztuka->lokalizacja() != m_oddzial) {
        if (blad) *blad = sztuka->nazwa() + " jest w oddziale " + sztuka->lokalizacja() + " – stan zmienia tamten oddział";
        return false;
    }
    // Stan „wypożyczony” ustawia tylko wypożyczenie i zwrot – inaczej pliki przestałyby się zgadzać
    if (stan == StanSprzetu::Wypozyczony) {
        if (blad) *blad = "stan „wypożyczony” ustawia się przez wypożyczenie";
        return false;
    }
    if (sztuka->stan() == StanSprzetu::Wypozyczony) {
        if (blad) *blad = sztuka->nazwa() + " jest wypożyczony – najpierw zwrot";
        return false;
    }

    const StanSprzetu poprzedni = sztuka->stan();
    sztuka->ustawStan(stan);
    if (!m_repozytorium.zapiszSprzet(m_sprzet, blad)) {
        sztuka->ustawStan(poprzedni);
        return false;
    }
    zglos("zmiana_stanu", sztuka->uid(), {sztuka->uid()});
    return true;
}

// ------------------------------------------------------------------ klienci

const std::vector<Klient>& Wypozyczalnia::klienci() const
{
    return m_klienci;
}

const Klient* Wypozyczalnia::znajdzKlienta(const QString& id) const
{
    const QString szukany = id.trimmed().toUpper();
    for (const Klient& klient : m_klienci) {
        if (klient.id() == szukany) {
            return &klient;
        }
    }
    return nullptr;
}

std::vector<const Klient*> Wypozyczalnia::szukajKlientow(const QString& fraza) const
{
    std::vector<const Klient*> wynik;
    for (const Klient& klient : m_klienci) {
        if (!klient.usuniety() && klient.pasuje(fraza)) {
            wynik.push_back(&klient);
        }
    }
    return wynik;
}

bool Wypozyczalnia::dodajKlienta(const QString& imie, const QString& nazwisko, const QString& telefon,
                                 QString* idNowego, QString* blad, const Klient::Dodatki& dodatki)
{
    if (!moznaDodawac(blad)) {
        return false;
    }
    QString i = imie;
    QString n = nazwisko;
    QString t = telefon;
    const Klient::Dodatki d = czysteDodatki(dodatki);
    if (!sprawdzKlienta(i, n, t, !d.opiekun.isEmpty(), blad)) {
        return false;
    }

    const QString id = noweIdKlienta();
    m_klienci.emplace_back(id, i, n, t);
    m_klienci.back().ustawDodatki(d);
    if (!m_repozytorium.zapiszKlientow(m_klienci, blad)) {
        m_klienci.pop_back();
        return false;
    }
    if (idNowego) *idNowego = id;
    return true;
}

QString Wypozyczalnia::noweIdKlienta() const
{
    // Największy numer + 1; usunąć można tylko klienta bez wypożyczeń, więc nic nie wskazuje na jego ID
    static const QRegularExpression wzor("^K(\\d+)$");
    int najwiekszy = 0;
    for (const Klient& klient : m_klienci) {
        const QRegularExpressionMatch dopasowanie = wzor.match(klient.id());
        if (dopasowanie.hasMatch()) {
            najwiekszy = std::max(najwiekszy, dopasowanie.captured(1).toInt());
        }
    }
    return QString("K%1").arg(najwiekszy + 1, 6, 10, QChar('0'));
}

// ------------------------------------------------------------------ wypożyczenie

const Sprzet* Wypozyczalnia::sprzetDoWypozyczenia(const QString& uid, QString* blad) const
{
    const Sprzet* sztuka = znajdzSprzet(uid);
    if (!sztuka) {
        if (blad) *blad = "nieznany tag " + uid.trimmed().toUpper() + " – dodaj sprzęt w zakładce Sprzęt";
        return nullptr;
    }
    if (!sztuka->dostepny()) {
        if (blad) *blad = sztuka->nazwa() + ": " + stanDoWyswietlenia(sztuka->stan());
        return nullptr;
    }
    if (sztuka->lokalizacja() != m_oddzial) {
        if (blad) *blad = sztuka->nazwa() + " jest w oddziale " + sztuka->lokalizacja();
        return nullptr;
    }
    return sztuka;
}

Wypozyczalnia::Wycena Wypozyczalnia::wycen(const QStringList& uidy, int ile, const QString& taryfa,
                                           const Rezerwacja* rezerwacja, bool sprowadzone,
                                           const Cennik::Rabat& rabat) const
{
    const StrategiaCeny& wybrana = strategia(taryfa);
    Wycena wycena = policz(uidy, m_zegar.dzis(), ile, wybrana);
    if (rezerwacja && !wybrana.godzinowa()) {
        zastosujRezerwacje(wycena, uidy, ile, *rezerwacja);
    }
    if (rabat.procent > 0) {
        for (double& cena : wycena.ceny) {
            const double poRabacie = std::round(cena * (100.0 - rabat.procent)) / 100.0;
            wycena.rabatDodatkowy += cena - poRabacie;
            cena = poRabacie;
        }
        wycena.cena -= wycena.rabatDodatkowy;
        wycena.razem -= wycena.rabatDodatkowy;
    }
    if (sprowadzone) {
        for (auto cena = wycena.ceny.begin(); cena != wycena.ceny.end(); ++cena) {
            if (!zInnegoOddzialu(cena.key())) continue;
            *cena += m_cennik.oplaty().zamowienie;
            wycena.doplata += m_cennik.oplaty().zamowienie;
        }
        wycena.cena += wycena.doplata;
        wycena.razem += wycena.doplata;
    }
    return wycena;
}

bool Wypozyczalnia::zInnegoOddzialu(const QString& uid) const
{
    const Sprzet* sztuka = znajdzSprzet(uid);
    return sztuka && sztuka->oddzial() != m_oddzial;
}

QString Wypozyczalnia::najtanszaTaryfa(const QStringList& uidy, int dni) const
{
    QString najlepsza = strategia().klucz();
    double cena = wycen(uidy, dni, najlepsza).cena;
    for (const StrategiaCeny* taryfa : dostepneStrategie()) {
        if (taryfa->godzinowa()) continue;
        const double inna = wycen(uidy, dni, taryfa->klucz()).cena;
        if (inna < cena - 0.005) {
            cena = inna;
            najlepsza = taryfa->klucz();
        }
    }
    return najlepsza;
}

Wypozyczalnia::Wycena Wypozyczalnia::policz(const QStringList& uidy, const QDate& od, int ile,
                                            const StrategiaCeny& strategia) const
{
    std::vector<const Sprzet*> sztuki;
    for (const QString& uid : uidy) {
        if (const Sprzet* sztuka = znajdzSprzet(uid)) sztuki.push_back(sztuka);
    }
    return wycenZestaw(sztuki, m_cennik, strategia, od, ile);
}

Wypozyczalnia::Wycena Wypozyczalnia::wycenZestaw(const std::vector<const Sprzet*>& sztuki, const Cennik& cennik,
                                                 const StrategiaCeny& strategia, const QDate& od, int ile)
{
    // Polimorfizm: cena przez StrategiaCeny& – tu nie wiadomo, jak strategia ją liczy
    Wycena wycena;
    const StrategiaCeny::Okres okres{od, std::max(1, ile)};
    QMap<QString, QStringList> wolne;   // typ → sztuki, które nie są jeszcze w żadnym komplecie
    for (const Sprzet* sztuka : sztuki) {
        wycena.ceny.insert(sztuka->uid(), strategia.cena(*sztuka, okres));
        wycena.kaucja += strategia.kaucja(*sztuka);
        wolne[sztuka->typ()].append(sztuka->uid());
    }

    // Komplety w kolejności z pliku; każda sztuka najwyżej w jednym
    for (const Cennik::Komplet& komplet : cennik.komplety()) {
        while (std::all_of(komplet.typy.begin(), komplet.typy.end(),
                           [&wolne](const QString& typ) { return !wolne.value(typ).isEmpty(); })) {
            for (const QString& typ : komplet.typy) {
                double& cena = wycena.ceny[wolne[typ].takeFirst()];
                // Do pełnych groszy – tak samo zapisze się w pliku
                const double poRabacie = std::round(cena * (100.0 - komplet.rabatProcent)) / 100.0;
                wycena.rabat += cena - poRabacie;
                cena = poRabacie;
            }
            wycena.komplety.append(komplet.nazwa);
        }
    }

    for (const double cena : wycena.ceny) {
        wycena.cena += cena;
    }
    wycena.razem = wycena.cena + wycena.kaucja;
    return wycena;
}

bool Wypozyczalnia::wypozycz(const QString& idKlienta, const QStringList& uidy, int ile,
                             QString* idNowego, QString* blad, const QString& taryfa, const Rezerwacja* rezerwacja,
                             bool sprowadzone, const Cennik::Rabat& rabat)
{
    const Klient* klient = znajdzKlienta(idKlienta);
    if (!klient) {
        if (blad) *blad = "nieznany klient " + idKlienta;
        return false;
    }
    if (uidy.isEmpty()) {
        if (blad) *blad = "nie zeskanowano żadnego sprzętu";
        return false;
    }
    const StrategiaCeny* strategia = znajdzStrategie(taryfa);
    if (!strategia || !strategia->dostepna()) {
        if (blad) *blad = "nieznana taryfa „" + taryfa + "”";
        return false;
    }
    if (rabat.procent < 0 || rabat.procent > 99 || (rabat.procent > 0 && rabat.powod.trimmed().isEmpty())) {
        if (blad) *blad = "rabat musi mieć powód i wynosić od 0 do 99%";
        return false;
    }
    if (ile < 1) {
        if (blad) *blad = QString("wypożyczenie musi trwać co najmniej 1 ") + (strategia->godzinowa() ? "godzinę" : "dzień");
        return false;
    }
    if (strategia->godzinowa() && ile > MAKS_GODZIN) {
        if (blad) *blad = QString("na godziny można wypożyczyć najwyżej na %1 godz.").arg(MAKS_GODZIN);
        return false;
    }

    // Każda sztuka raz i każda dostępna w tym oddziale
    QStringList czyste;
    for (const QString& uid : uidy) {
        const QString u = uid.trimmed().toUpper();
        if (czyste.contains(u)) {
            if (blad) *blad = "sprzęt " + u + " zeskanowano dwa razy";
            return false;
        }
        if (!sprzetDoWypozyczenia(u, blad)) {
            return false;
        }
        czyste.append(u);
    }

    const QDateTime teraz = m_zegar.teraz();
    const QDate dzis = teraz.date();
    const QString id = noweIdWypozyczenia();
    const Wycena wycena = wycen(czyste, ile, taryfa, rezerwacja, sprowadzone, rabat);
    Wypozyczenie nowe(id, klient->id(), m_oddzial, dzis, strategia->godzinowa() ? dzis : dzis.addDays(ile),
                      wycena.kaucja);
    nowe.ustawTaryfe(strategia->klucz());
    nowe.ustawPracownika(m_pracownik);
    if (rabat.procent > 0) {
        QString powod = rabat.powod;
        nowe.ustawUwagi(QString("rabat %1%: %2").arg(rabat.procent).arg(powod.replace(';', ',').simplified()));
    }
    if (strategia->godzinowa()) {
        nowe.ustawGodziny(teraz.time(), ile);
    }
    for (const QString& uid : czyste) {
        nowe.dodajPozycje(Wypozyczenie::Pozycja(uid, wycena.ceny.value(uid)));
    }

    m_wypozyczenia.push_back(nowe);
    for (const QString& uid : czyste) {
        sprzetDoZmiany(uid)->ustawStan(StanSprzetu::Wypozyczony);
    }

    if (!zapiszWszystko(blad)) {
        // Cofnięcie w pamięci i próba przywrócenia plików
        m_wypozyczenia.pop_back();
        for (const QString& uid : czyste) {
            sprzetDoZmiany(uid)->ustawStan(StanSprzetu::Dostepny);
        }
        zapiszWszystko(nullptr);
        return false;
    }
    Krok krok{id, std::nullopt, {}};
    for (const QString& uid : czyste) {
        krok.sprzet.push_back({uid, StanSprzetu::Dostepny, m_oddzial, StanSprzetu::Wypozyczony});
    }
    zapamietaj(std::move(krok));
    m_zaplecze->zdejmij(czyste);   // wydane, więc już nie odłożone; błąd zapisu nic tu nie zmienia
    const QString idRezerwacji = rezerwacja ? rezerwacja->id() : QString();
    zglos("wypozyczenie", czyste.size() == 1 ? czyste.first() : QString(), czyste, &m_wypozyczenia.back(), idRezerwacji);
    m_rezerwacje.removeIf([&idRezerwacji](const Rezerwacja& r) { return r.id() == idRezerwacji; });   // odebrana
    if (idNowego) *idNowego = id;
    return true;
}

QString Wypozyczalnia::noweIdWypozyczenia() const
{
    // "<ODDZIAL>-000123": największy numer tego oddziału + 1
    const QRegularExpression wzor("^" + QRegularExpression::escape(m_oddzial) + "-(\\d+)$");
    int najwiekszy = m_numerZSerwera;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const QRegularExpressionMatch dopasowanie = wzor.match(w.id());
        if (dopasowanie.hasMatch()) {
            najwiekszy = std::max(najwiekszy, dopasowanie.captured(1).toInt());
        }
    }
    return QString("%1-%2").arg(m_oddzial).arg(najwiekszy + 1, 6, 10, QChar('0'));
}

bool Wypozyczalnia::przedluz(const QString& idWypozyczenia, int dodatkowe, double* doplata, QString* blad)
{
    Wypozyczenie* w = const_cast<Wypozyczenie*>(znajdzWypozyczenie(idWypozyczenia));
    if (!w) {
        if (blad) *blad = "nieznane wypożyczenie " + idWypozyczenia;
        return false;
    }
    if (!w->otwarte()) {
        if (blad) *blad = "wypożyczenie " + w->id() + " jest już zamknięte";
        return false;
    }
    const StrategiaCeny& taryfa = strategia(w->taryfa());
    if (dodatkowe < 1) {
        if (blad) *blad = QString("przedłużenie o co najmniej 1 ") + (taryfa.godzinowa() ? "godzinę" : "dzień");
        return false;
    }
    if (taryfa.godzinowa() && w->godziny() + dodatkowe > MAKS_GODZIN) {
        if (blad) *blad = QString("na godziny można wypożyczyć najwyżej na %1 godz.").arg(MAKS_GODZIN);
        return false;
    }

    const Wypozyczenie poprzednie = *w;
    *w = przedluzone(poprzednie, dodatkowe, doplata);
    if (!m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, blad)) {
        *w = poprzednie;
        return false;
    }
    zapamietaj({w->id(), poprzednie, {}});
    zglos("przedluzenie", QString(), {}, w);
    return true;
}

double Wypozyczalnia::kosztPrzedluzenia(const QString& idWypozyczenia, int dodatkowe) const
{
    const Wypozyczenie* w = znajdzWypozyczenie(idWypozyczenia);
    double doplata = 0.0;
    if (w && dodatkowe > 0) przedluzone(*w, dodatkowe, &doplata);
    return doplata;
}

Wypozyczenie Wypozyczalnia::przedluzone(Wypozyczenie w, int dodatkowe, double* doplata) const
{
    const StrategiaCeny& taryfa = strategia(w.taryfa());
    // Komplety liczone ze wszystkich sztuk, także już oddanych – rabat z wypożyczenia zostaje.
    // Sztuki oddane w ramach wymiany pomijamy: w komplecie jest ta, na którą je wymieniono.
    QStringList uidy;
    for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
        if (!p.wymieniona()) uidy.append(p.uid());
    }
    const Wycena przed = policz(uidy, w.dataOd(), w.okres(), taryfa);
    if (taryfa.godzinowa()) {
        w.ustawGodziny(w.godzinaOd(), w.godziny() + dodatkowe);
    } else {
        w.przedluz(w.dataDo().addDays(dodatkowe));
    }
    const Wycena po = policz(uidy, w.dataOd(), w.okres(), taryfa);

    // Niezwrócone sztuki drożeją o różnicę między dłuższym a dotychczasowym okresem,
    // więc cena z rezerwacji i dopłata za sprowadzenie zostają
    double roznica = 0.0;
    for (Wypozyczenie::Pozycja& p : w.pozycje()) {
        if (p.zwrocona()) continue;
        const double wiecej = po.ceny.value(p.uid()) - przed.ceny.value(p.uid());
        roznica += wiecej;
        p.ustawCene(p.cena() + wiecej);
    }
    if (doplata) *doplata = roznica;
    return w;
}

bool Wypozyczalnia::wymien(const QString& uidStarej, const QString& uidNowej, bool niesprawna, QString* blad)
{
    const QString stary = uidStarej.trimmed().toUpper();
    const QString nowy = uidNowej.trimmed().toUpper();
    Wypozyczenie* w = wypozyczenieDoZmiany(stary);
    Sprzet* oddawana = sprzetDoZmiany(stary);
    if (!w || !oddawana) {
        if (blad) *blad = "sprzęt " + stary + " nie jest wypożyczony";
        return false;
    }
    if (!sprzetDoWypozyczenia(nowy, blad)) {
        return false;
    }
    Sprzet* wydawana = sprzetDoZmiany(nowy);
    if (wydawana->typ() != oddawana->typ()) {
        if (blad) *blad = "wymienić można na ten sam rodzaj sprzętu (" + oddawana->typ() + "), a to jest " + wydawana->typ();
        return false;
    }
    if (w->pozycja(nowy)) {
        if (blad) *blad = wydawana->nazwa() + " był(a) już w tym wypożyczeniu";
        return false;
    }

    // Stara pozycja zostaje jako oddana za 0 zł, a jej cena przechodzi na nową – suma się nie zmienia
    const Wypozyczenie poprzednie = *w;
    const QString poprzedniaLokalizacja = oddawana->lokalizacja();
    const double cena = w->pozycja(stary)->cena();
    w->pozycja(stary)->ustawCene(0.0);
    w->pozycja(stary)->zwroc(m_zegar.dzis(), 0.0, m_pracownik, "wymiana na " + nowy);
    w->dodajPozycje(Wypozyczenie::Pozycja(nowy, cena));
    oddawana->ustawStan(niesprawna ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny);
    oddawana->ustawLokalizacje(m_oddzial);
    wydawana->ustawStan(StanSprzetu::Wypozyczony);
    if (!zapiszWszystko(blad)) {
        *w = poprzednie;
        oddawana->ustawStan(StanSprzetu::Wypozyczony);
        oddawana->ustawLokalizacje(poprzedniaLokalizacja);
        wydawana->ustawStan(StanSprzetu::Dostepny);
        zapiszWszystko(nullptr);
        return false;
    }
    m_kroki.clear();   // wymianę odkręca się wymianą
    zglos("zwrot", stary, {stary, nowy}, w);
    return true;
}

// ------------------------------------------------------------------ zwrot

const Wypozyczenie* Wypozyczalnia::wypozyczenieSprzetu(const QString& uid) const
{
    const QString szukany = uid.trimmed().toUpper();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const Wypozyczenie::Pozycja* p = w.pozycja(szukany);
        if (w.otwarte() && p && !p->zwrocona()) {
            return &w;
        }
    }
    return nullptr;
}

Wypozyczenie* Wypozyczalnia::wypozyczenieDoZmiany(const QString& uid)
{
    return const_cast<Wypozyczenie*>(wypozyczenieSprzetu(uid));
}

bool Wypozyczalnia::zwroc(const QString& uid, bool uszkodzony, WynikZwrotu* wynik, QString* blad, double oplata,
                          double zaSpoznienie, const QString& powod)
{
    return zakonczSztuke(uid, uszkodzony ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny, wynik, blad, oplata,
                         zaSpoznienie, powod);
}

bool Wypozyczalnia::zglosZgubienie(const QString& uid, WynikZwrotu* wynik, QString* blad, double oplata,
                                   double zaSpoznienie, const QString& powod)
{
    return zakonczSztuke(uid, StanSprzetu::Zgubiony, wynik, blad, oplata, zaSpoznienie, powod);
}

Wypozyczalnia::WynikZwrotu Wypozyczalnia::kosztZwrotu(const QString& uid, StanSprzetu stan, double oplata,
                                                      double zaSpoznienie) const
{
    const Sprzet* sztuka = znajdzSprzet(uid);
    const Wypozyczenie* w = wypozyczenieSprzetu(uid);
    return sztuka && w ? policzKary(*w, *sztuka, stan, oplata, zaSpoznienie) : WynikZwrotu{};
}

Wypozyczalnia::WynikZwrotu Wypozyczalnia::policzKary(const Wypozyczenie& w, const Sprzet& sztuka,
                                                     StanSprzetu nowyStan, double oplata, double zaSpoznienie) const
{
    // Kary przez StrategiaCeny& (polimorfizm)
    const StrategiaCeny& taryfa = strategia(w.taryfa());
    const QDateTime teraz = m_zegar.teraz();
    WynikZwrotu wy;
    wy.idWypozyczenia = w.id();
    wy.dniSpoznienia = w.dniSpoznienia(teraz.date());
    wy.godzinySpoznienia = w.godzinySpoznienia(teraz);
    wy.karaSpoznienie = taryfa.karaZaSpoznienie(sztuka, wy.dniSpoznienia)
                        + taryfa.doplataZaGodziny(sztuka, wy.godzinySpoznienia);
    // Obsługa może kwotę z cennika obniżyć, nigdy podnieść
    if (zaSpoznienie >= 0) {
        wy.karaSpoznienie = std::min(zaSpoznienie, wy.karaSpoznienie);
    }
    if (nowyStan == StanSprzetu::Zgubiony) {
        const double zCennika = taryfa.karaZaZgubienie(sztuka);
        wy.karaUszkodzenie = oplata < 0 ? zCennika : std::min(oplata, zCennika);
    } else if (nowyStan == StanSprzetu::Uszkodzony) {
        const double zCennika = taryfa.karaZaUszkodzenie(sztuka);
        wy.karaUszkodzenie = oplata < 0 ? zCennika : std::min(oplata, zCennika);
    }
    wy.kara = wy.karaSpoznienie + wy.karaUszkodzenie;
    return wy;
}

bool Wypozyczalnia::zakonczSztuke(const QString& uid, StanSprzetu nowyStan, WynikZwrotu* wynik, QString* blad,
                                  double oplata, double zaSpoznienie, const QString& powod)
{
    const QString u = uid.trimmed().toUpper();
    Sprzet* sztuka = sprzetDoZmiany(u);
    if (!sztuka) {
        if (blad) *blad = "nieznany tag " + u;
        return false;
    }
    Wypozyczenie* w = wypozyczenieDoZmiany(u);
    if (!w) {
        if (blad) *blad = sztuka->nazwa() + " nie jest wypożyczony";
        return false;
    }

    const QDate dzis = m_zegar.dzis();
    WynikZwrotu wy = policzKary(*w, *sztuka, nowyStan, oplata, zaSpoznienie);
    QString uwagi = powod;
    uwagi = uwagi.replace(';', ',').simplified();   // średnik rozdziela pola w pliku

    const Wypozyczenie poprzednie = *w;
    const StanSprzetu poprzedniStan = sztuka->stan();
    const QString poprzedniaLokalizacja = sztuka->lokalizacja();

    w->pozycja(u)->zwroc(dzis, wy.kara, m_pracownik, uwagi);
    sztuka->ustawStan(nowyStan);
    if (nowyStan != StanSprzetu::Zgubiony) {
        sztuka->ustawLokalizacje(m_oddzial);   // oddany w tym oddziale
    }
    if (w->wszystkoZwrocone()) {
        w->zamknij();
        wy.wszystkoZwrocone = true;
        wy.rozliczenie = w->kaucja() - w->sumaKar();
    }

    if (!zapiszWszystko(blad)) {
        *w = poprzednie;
        sztuka->ustawStan(poprzedniStan);
        sztuka->ustawLokalizacje(poprzedniaLokalizacja);
        zapiszWszystko(nullptr);
        return false;
    }
    zapamietaj({w->id(), poprzednie, {{u, poprzedniStan, poprzedniaLokalizacja, nowyStan}}});
    zglos("zwrot", u, {u}, w);
    if (wynik) *wynik = wy;
    return true;
}

double Wypozyczalnia::doOddania(const QString& uid, const Wypozyczenie** wypozyczenie) const
{
    const Sprzet* sztuka = znajdzSprzet(uid);
    if (!sztuka || sztuka->lokalizacja() != m_oddzial || wypozyczenieSprzetu(uid)) {
        return 0.0;
    }
    const Wypozyczenie* ostatnie = nullptr;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const Wypozyczenie::Pozycja* p = w.pozycja(sztuka->uid());
        if (p && (!ostatnie || p->dataZwrotu() >= ostatnie->pozycja(sztuka->uid())->dataZwrotu())) ostatnie = &w;
    }
    if (!ostatnie) {
        return 0.0;
    }
    // Kara w pliku to suma; za spóźnienie nic się nie oddaje
    const Wypozyczenie::Pozycja& p = *ostatnie->pozycja(sztuka->uid());
    const StrategiaCeny& taryfa = strategia(ostatnie->taryfa());
    // Przy obniżonej karze (jest powód) nie wiadomo, ile z niej było za spóźnienie – decyduje obsługa
    const double zaSpoznienie = p.uwagi().isEmpty()
        ? taryfa.karaZaSpoznienie(*sztuka, ostatnie->dniSpoznienia(p.dataZwrotu())) : 0.0;
    if (wypozyczenie) *wypozyczenie = ostatnie;
    return std::max(0.0, std::min(p.kara() - zaSpoznienie, taryfa.karaZaUszkodzenie(*sztuka)));
}

bool Wypozyczalnia::oddajRoznice(const QString& uid, double kwota, QString* blad)
{
    const Wypozyczenie* w = nullptr;
    const double najwyzej = doOddania(uid, &w);
    if (kwota <= 0 || kwota > najwyzej + 0.005) {   // z dokładnością do grosza
        if (blad) *blad = QString("oddać można najwyżej %1 zł").arg(najwyzej, 0, 'f', 2);
        return false;
    }
    const QString u = uid.trimmed().toUpper();
    Wypozyczenie::Pozycja& p = *const_cast<Wypozyczenie*>(w)->pozycja(u);
    const Wypozyczenie::Pozycja poprzednia = p;
    p.zwroc(p.dataZwrotu(), std::max(0.0, p.kara() - kwota), p.pracownikZwrotu(), p.uwagi());
    if (!m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, blad)) {
        p = poprzednia;
        return false;
    }
    zglos("zwrot", u, {u}, w);
    return true;
}

// ------------------------------------------------------------------ wypożyczenia (listy)

const std::vector<Wypozyczenie>& Wypozyczalnia::wypozyczenia() const
{
    return m_wypozyczenia;
}

const Wypozyczenie* Wypozyczalnia::znajdzWypozyczenie(const QString& id) const
{
    const QString szukany = id.trimmed().toUpper();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.id() == szukany) {
            return &w;
        }
    }
    return nullptr;
}

const Klient* Wypozyczalnia::takiSamKlient(const QString& nazwisko, const QString& telefon) const
{
    const Klient szukany({}, {}, nazwisko.simplified(), telefon.simplified());
    const auto znaleziony = std::find_if(m_klienci.begin(), m_klienci.end(), [&szukany](const Klient& k) {
        return !k.usuniety() && k.taSamaOsoba(szukany);
    });
    return znaleziony == m_klienci.end() ? nullptr : &*znaleziony;
}

bool Wypozyczalnia::maPrzeterminowane(const QString& idKlienta) const
{
    const QString szukany = idKlienta.trimmed().toUpper();
    const QDateTime teraz = m_zegar.teraz();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.idKlienta() == szukany && w.przeterminowane(teraz)) {
            return true;
        }
    }
    return false;
}

QSet<QString> Wypozyczalnia::spoznieni() const
{
    QSet<QString> wynik;
    for (const Wypozyczenie* w : przeterminowane()) {
        wynik.insert(w->idKlienta());
    }
    return wynik;
}

std::vector<const Wypozyczenie*> Wypozyczalnia::przeterminowane() const
{
    std::vector<const Wypozyczenie*> wynik;
    const QDateTime teraz = m_zegar.teraz();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.przeterminowane(teraz)) {
            wynik.push_back(&w);
        }
    }
    return wynik;
}

std::vector<const Wypozyczenie*> Wypozyczalnia::otwarte() const
{
    std::vector<const Wypozyczenie*> wynik;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.otwarte()) {
            wynik.push_back(&w);
        }
    }
    return wynik;
}

std::vector<const Wypozyczenie*> Wypozyczalnia::szukajOtwartych(const QString& fraza) const
{
    const QString f = fraza.trimmed();
    QSet<QString> klienci;
    for (const Klient* klient : szukajKlientow(f)) {
        klienci.insert(klient->id());
    }
    // Bez cyfry to nie numer – inaczej „zak” pasowałoby do każdego ZAKOPANE-…
    const bool numer = std::any_of(f.begin(), f.end(), [](QChar znak) { return znak.isDigit(); });
    std::vector<const Wypozyczenie*> wynik;
    for (const Wypozyczenie* w : otwarte()) {
        if (klienci.contains(w->idKlienta()) || (numer && w->id().contains(f, Qt::CaseInsensitive))) {
            wynik.push_back(w);
        }
    }
    return wynik;
}

// ------------------------------------------------------------------ zapis i synchronizacja

void Wypozyczalnia::ustawKolejke(KolejkaSync* kolejka)
{
    m_kolejka = kolejka;
}

void Wypozyczalnia::zglos(const QString& typ, const QString& uid, const QStringList& uidySprzetu,
                          const Wypozyczenie* wypozyczenie, const QString& idRezerwacji)
{
    if (!m_kolejka) {
        return;
    }
    auto wiersze = [this](const QStringList& uidy) {
        QJsonArray wynik;
        for (const QString& u : uidy) {
            if (const Sprzet* s = znajdzSprzet(u)) wynik.append(KolejkaSync::wierszSprzetu(*s));
        }
        return wynik;
    };
    QJsonObject dane;
    if (!uidySprzetu.isEmpty()) {
        dane["sprzet"] = wiersze(uidySprzetu);
    }
    if (wypozyczenie) {
        // Pozostałe sztuki i wcześniejsze zwroty tylko na wypadek, gdyby serwer ich nie znał
        // (np. dane przykładowe) – ich stan mógł zmienić inny oddział
        QStringList powiazane;
        QJsonArray pozycje;
        QJsonArray wczesniejsze;
        for (const Wypozyczenie::Pozycja& p : wypozyczenie->pozycje()) {
            const bool zmieniana = uidySprzetu.contains(p.uid());
            if (!zmieniana) powiazane.append(p.uid());
            (p.zwrocona() && !zmieniana ? wczesniejsze : pozycje)
                .append(KolejkaSync::wierszPozycji(*wypozyczenie, p.uid(), m_oddzial));
        }
        dane["wypozyczenie"] = KolejkaSync::wierszWypozyczenia(*wypozyczenie, znajdzKlienta(wypozyczenie->idKlienta()),
                                                               idRezerwacji);
        dane["pozycje"] = pozycje;
        if (!powiazane.isEmpty()) dane["sprzet_powiazany"] = wiersze(powiazane);
        if (!wczesniejsze.isEmpty()) dane["pozycje_wczesniejsze"] = wczesniejsze;
        dane["taryfa"] = wypozyczenie->taryfa();   // tylko w logu operacji – tabela na serwerze nie ma tej kolumny
    }
    zglosDane(typ, uid, dane);
}

void Wypozyczalnia::zglosDane(const QString& typ, const QString& uid, QJsonObject dane)
{
    if (!m_kolejka) {
        return;
    }
    if (!m_pracownik.isEmpty()) {
        dane["pracownik"] = m_pracownik;   // też tylko w logu operacji
    }

    // Dane są już zapisane w plikach – błąd kolejki nie cofa operacji, tylko ostrzega
    QString blad;
    const QTime teraz = QTime::currentTime();
    const QDateTime czas(m_zegar.dzis(), QTime(teraz.hour(), teraz.minute(), teraz.second()));   // jak w pliku
    if (!m_kolejka->dodaj(typ, uid, czas, dane, &blad)) {
        qWarning("Kolejka synchronizacji: %s", qPrintable(blad));
    }
}

bool Wypozyczalnia::zapiszWszystko(QString* blad)
{
    return m_repozytorium.zapiszSprzet(m_sprzet, blad)
        && m_repozytorium.zapiszKlientow(m_klienci, blad)
        && m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, blad);
}
