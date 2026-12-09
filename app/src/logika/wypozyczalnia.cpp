// Wypozyczalnia – wczytanie danych, sprzęt, klienci, wypożyczenie, przedłużenie, zwrot, kary.

#include "logika/wypozyczalnia.h"

#include <algorithm>

#include <QDateTime>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

#include "czytnik/czytnik.h"
#include "dane/kolejka_sync.h"
#include "dane/repozytorium.h"
#include "logika/strategia_ceny.h"
#include "logika/zegar.h"

Wypozyczalnia::Wypozyczalnia(Repozytorium& repozytorium, const Zegar& zegar, const QString& oddzial)
    : m_repozytorium(repozytorium)
    , m_zegar(zegar)
    , m_oddzial(oddzial.trimmed().toUpper())
    , m_strategia(std::make_unique<CenaDzienna>(m_cennik))
{
}

// Destruktor tutaj, bo w nagłówku StrategiaCeny jest tylko zapowiedziana (unique_ptr musi znać pełny typ)
Wypozyczalnia::~Wypozyczalnia() = default;

// ------------------------------------------------------------------ wczytanie

bool Wypozyczalnia::wczytaj(QString* blad)
{
    // Najpierw wszystko do zmiennych tymczasowych – przy błędzie dane w pamięci zostają bez zmian
    std::vector<std::unique_ptr<Sprzet>> sprzet;
    std::vector<Klient> klienci;
    std::vector<Wypozyczenie> wypozyczenia;
    Cennik cennik;

    // Polimorfizm: Repozytorium& – tu nie wiadomo, czy dane są w plikach, czy na serwerze
    if (!m_repozytorium.wczytajCennik(cennik, blad)
        || !m_repozytorium.wczytajSprzet(sprzet, blad)
        || !m_repozytorium.wczytajKlientow(klienci, blad)
        || !m_repozytorium.wczytajWypozyczenia(wypozyczenia, blad)) {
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
    m_cennik = cennik;   // strategia trzyma referencję do m_cennik, więc widzi nowy cennik
    return true;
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

const StrategiaCeny& Wypozyczalnia::strategia() const
{
    return *m_strategia;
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
    if (!Czytnik::poprawnyUid(nowy->uid())) {
        if (blad) *blad = "niepoprawny UID „" + nowy->uid() + "”";
        return false;
    }
    if (znajdzSprzet(nowy->uid())) {
        if (blad) *blad = "sprzęt z UID " + nowy->uid() + " już jest";
        return false;
    }
    if (nowy->nazwa().trimmed().isEmpty()) {
        if (blad) *blad = "brak nazwy sprzętu";
        return false;
    }
    if (!m_cennik.zawiera(nowy->typ())) {
        if (blad) *blad = "brak typu „" + nowy->typ() + "” w cenniku";
        return false;
    }
    // Cechy muszą dać się odczytać z pliku – inaczej następne wczytanie by się nie udało
    std::unique_ptr<Sprzet> proba = Sprzet::utworz(nowy->typ(), nowy->uid(), nowy->nazwa());
    if (!proba || !proba->ustawCechy(nowy->cechyTekst())) {
        if (blad) *blad = "niepoprawne cechy „" + nowy->cechyTekst() + "” dla typu " + nowy->typ();
        return false;
    }
    if (nowy->oddzial().isEmpty()) {
        nowy->ustawOddzial(m_oddzial);
    }
    if (nowy->lokalizacja().isEmpty()) {
        nowy->ustawLokalizacje(m_oddzial);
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
        if (klient.pasuje(fraza)) {
            wynik.push_back(&klient);
        }
    }
    return wynik;
}

bool Wypozyczalnia::dodajKlienta(const QString& imie, const QString& nazwisko, const QString& telefon,
                                 QString* idNowego, QString* blad)
{
    const QString i = imie.trimmed();
    const QString n = nazwisko.trimmed();
    const QString t = telefon.trimmed();
    if (i.isEmpty() || n.isEmpty()) {
        if (blad) *blad = "podaj imię i nazwisko";
        return false;
    }
    static const QRegularExpression wzorTelefonu("^\\+?[0-9 -]{9,}$");
    if (!t.isEmpty() && !wzorTelefonu.match(t).hasMatch()) {
        if (blad) *blad = "niepoprawny numer telefonu „" + t + "”";
        return false;
    }

    const QString id = noweIdKlienta();
    m_klienci.emplace_back(id, i, n, t);
    if (!m_repozytorium.zapiszKlientow(m_klienci, blad)) {
        m_klienci.pop_back();
        return false;
    }
    if (idNowego) *idNowego = id;
    return true;
}

QString Wypozyczalnia::noweIdKlienta() const
{
    // Największy numer + 1; ID nie są używane ponownie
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

Wypozyczalnia::Wycena Wypozyczalnia::wycen(const QStringList& uidy, int dni) const
{
    // Polimorfizm: cena przez StrategiaCeny& – tu nie wiadomo, jak strategia ją liczy
    Wycena wycena;
    for (const QString& uid : uidy) {
        if (const Sprzet* sztuka = znajdzSprzet(uid)) {
            wycena.cena += m_strategia->cena(*sztuka, std::max(1, dni));
            wycena.kaucja += m_strategia->kaucja(*sztuka);
        }
    }
    wycena.razem = wycena.cena + wycena.kaucja;
    return wycena;
}

bool Wypozyczalnia::wypozycz(const QString& idKlienta, const QStringList& uidy, int dni,
                             QString* idNowego, QString* blad)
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
    if (dni < 1) {
        if (blad) *blad = "wypożyczenie musi trwać co najmniej 1 dzień";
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

    const QDate dzis = m_zegar.dzis();
    const QString id = noweIdWypozyczenia();
    const Wycena wycena = wycen(czyste, dni);
    Wypozyczenie nowe(id, klient->id(), m_oddzial, dzis, dzis.addDays(dni), wycena.kaucja);
    for (const QString& uid : czyste) {
        nowe.dodajPozycje(Wypozyczenie::Pozycja(uid, m_strategia->cena(*znajdzSprzet(uid), dni)));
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
    zglos("wypozyczenie", czyste.size() == 1 ? czyste.first() : QString(), czyste, &m_wypozyczenia.back());
    if (idNowego) *idNowego = id;
    return true;
}

QString Wypozyczalnia::noweIdWypozyczenia() const
{
    // "<ODDZIAL>-000123": największy numer tego oddziału + 1
    const QRegularExpression wzor("^" + QRegularExpression::escape(m_oddzial) + "-(\\d+)$");
    int najwiekszy = 0;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const QRegularExpressionMatch dopasowanie = wzor.match(w.id());
        if (dopasowanie.hasMatch()) {
            najwiekszy = std::max(najwiekszy, dopasowanie.captured(1).toInt());
        }
    }
    return QString("%1-%2").arg(m_oddzial).arg(najwiekszy + 1, 6, 10, QChar('0'));
}

bool Wypozyczalnia::przedluz(const QString& idWypozyczenia, int dodatkoweDni, double* doplata, QString* blad)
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
    if (dodatkoweDni < 1) {
        if (blad) *blad = "przedłużenie o co najmniej 1 dzień";
        return false;
    }

    const Wypozyczenie poprzednie = *w;
    w->przedluz(w->dataDo().addDays(dodatkoweDni));

    // Nowa cena niezwróconych sztuk za cały (dłuższy) okres; dopłata = różnica
    double roznica = 0.0;
    for (Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (p.zwrocona()) {
            continue;
        }
        const double nowaCena = m_strategia->cena(*znajdzSprzet(p.uid()), w->liczbaDni());
        roznica += nowaCena - p.cena();
        p.ustawCene(nowaCena);
    }

    if (!m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, blad)) {
        *w = poprzednie;
        return false;
    }
    zglos("przedluzenie", QString(), {}, w);
    if (doplata) *doplata = roznica;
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

bool Wypozyczalnia::zwroc(const QString& uid, bool uszkodzony, WynikZwrotu* wynik, QString* blad)
{
    return zakonczSztuke(uid, uszkodzony ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny, wynik, blad);
}

bool Wypozyczalnia::zglosZgubienie(const QString& uid, WynikZwrotu* wynik, QString* blad)
{
    return zakonczSztuke(uid, StanSprzetu::Zgubiony, wynik, blad);
}

bool Wypozyczalnia::zakonczSztuke(const QString& uid, StanSprzetu nowyStan, WynikZwrotu* wynik, QString* blad)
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

    // Kary przez StrategiaCeny& (polimorfizm)
    const QDate dzis = m_zegar.dzis();
    WynikZwrotu wy;
    wy.idWypozyczenia = w->id();
    wy.dniSpoznienia = w->dniSpoznienia(dzis);
    wy.karaSpoznienie = m_strategia->karaZaSpoznienie(*sztuka, wy.dniSpoznienia);
    if (nowyStan == StanSprzetu::Zgubiony) {
        wy.karaUszkodzenie = m_strategia->karaZaZgubienie(*sztuka);
    } else if (nowyStan == StanSprzetu::Uszkodzony) {
        wy.karaUszkodzenie = m_strategia->karaZaUszkodzenie(*sztuka);
    }
    wy.kara = wy.karaSpoznienie + wy.karaUszkodzenie;

    const Wypozyczenie poprzednie = *w;
    const StanSprzetu poprzedniStan = sztuka->stan();
    const QString poprzedniaLokalizacja = sztuka->lokalizacja();

    w->pozycja(u)->zwroc(dzis, wy.kara);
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
    zglos("zwrot", u, {u}, w);
    if (wynik) *wynik = wy;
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

bool Wypozyczalnia::maPrzeterminowane(const QString& idKlienta) const
{
    const QString szukany = idKlienta.trimmed().toUpper();
    const QDate dzis = m_zegar.dzis();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.idKlienta() == szukany && w.przeterminowane(dzis)) {
            return true;
        }
    }
    return false;
}

std::vector<const Wypozyczenie*> Wypozyczalnia::przeterminowane() const
{
    std::vector<const Wypozyczenie*> wynik;
    const QDate dzis = m_zegar.dzis();
    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (w.przeterminowane(dzis)) {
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

// ------------------------------------------------------------------ zapis i synchronizacja

void Wypozyczalnia::ustawKolejke(KolejkaSync* kolejka)
{
    m_kolejka = kolejka;
}

void Wypozyczalnia::zglos(const QString& typ, const QString& uid, const QStringList& uidySprzetu,
                          const Wypozyczenie* wypozyczenie)
{
    if (!m_kolejka) {
        return;
    }
    QJsonObject dane;
    QJsonArray sprzet;
    for (const QString& u : uidySprzetu) {
        if (const Sprzet* s = znajdzSprzet(u)) sprzet.append(KolejkaSync::wierszSprzetu(*s));
    }
    if (!sprzet.isEmpty()) {
        dane["sprzet"] = sprzet;
    }
    if (wypozyczenie) {
        dane["wypozyczenie"] = KolejkaSync::wierszWypozyczenia(*wypozyczenie, znajdzKlienta(wypozyczenie->idKlienta()));
        QJsonArray pozycje;
        for (const Wypozyczenie::Pozycja& p : wypozyczenie->pozycje()) {
            pozycje.append(KolejkaSync::wierszPozycji(*wypozyczenie, p.uid(), m_oddzial));
        }
        dane["pozycje"] = pozycje;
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
