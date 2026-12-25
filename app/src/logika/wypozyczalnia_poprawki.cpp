// Wypozyczalnia – poprawianie danych sprzętu i klientów, wymiana zniszczonej naklejki, usuwanie danych klientów.
//
// RODO: na prośbę klienta usuwamy jego dane od razu, chyba że rozliczeń trzeba jeszcze pilnować. Bez prośby znikają same
// po LATA_DANYCH od końca roku, w którym skończyło się ostatnie wypożyczenie. Na serwerze robi to samo funkcja porzadki().

#include "logika/wypozyczalnia.h"

#include <algorithm>

#include <QRegularExpression>

#include "czytnik/czytnik.h"
#include "dane/kolejka_sync.h"
#include "dane/repozytorium.h"
#include "logika/zegar.h"

namespace {

const QDate BEZ_KONCA(9999, 12, 31);   // niezwrócony sprzęt

}  // namespace

// ------------------------------------------------------------------ sprzęt

bool Wypozyczalnia::sprawdzSprzet(const Sprzet& sztuka, QString* blad) const
{
    if (!Czytnik::poprawnyUid(sztuka.uid())) {
        if (blad) *blad = "niepoprawny UID „" + sztuka.uid() + "”";
        return false;
    }
    if (sztuka.nazwa().replace(';', ' ').trimmed().isEmpty()) {   // średnik rozdziela pola w pliku
        if (blad) *blad = "brak nazwy sprzętu";
        return false;
    }
    if (!m_cennik.zawiera(sztuka.typ())) {
        if (blad) *blad = "brak typu „" + sztuka.typ() + "” w cenniku";
        return false;
    }
    // Cechy muszą dać się odczytać z pliku – inaczej następne wczytanie by się nie udało
    std::unique_ptr<Sprzet> proba = Sprzet::utworz(sztuka.typ(), sztuka.uid(), sztuka.nazwa());
    if (!proba || !proba->ustawCechy(sztuka.cechyTekst())) {
        if (blad) *blad = "niepoprawne cechy „" + sztuka.cechyTekst() + "” dla typu " + sztuka.typ();
        return false;
    }
    return true;
}

std::unique_ptr<Sprzet> Wypozyczalnia::podmienSprzet(const QString& uid, std::unique_ptr<Sprzet> sztuka)
{
    const auto miejsce = std::find_if(m_sprzet.begin(), m_sprzet.end(),
                                      [&uid](const std::unique_ptr<Sprzet>& s) { return s->uid() == uid; });
    if (miejsce == m_sprzet.end()) {
        if (sztuka) m_sprzet.push_back(std::move(sztuka));
        return nullptr;
    }
    miejsce->swap(sztuka);
    if (!*miejsce) m_sprzet.erase(miejsce);
    return sztuka;
}

const Sprzet* Wypozyczalnia::sprzetDoPoprawy(const QString& uid, QString* blad) const
{
    const Sprzet* sztuka = znajdzSprzet(uid);
    if (!sztuka) {
        if (blad) *blad = "nieznany sprzęt " + uid;
        return nullptr;
    }
    if (sztuka->lokalizacja() != m_oddzial) {
        if (blad) *blad = sztuka->nazwa() + " jest w oddziale " + sztuka->lokalizacja() + " – poprawia go tamten oddział";
        return nullptr;
    }
    if (sztuka->stan() == StanSprzetu::Wypozyczony) {
        if (blad) *blad = sztuka->nazwa() + " jest wypożyczony – najpierw zwrot";
        return nullptr;
    }
    return sztuka;
}

bool Wypozyczalnia::zmienSprzet(const QString& uid, std::unique_ptr<Sprzet> poprawiony, QString* blad)
{
    const Sprzet* obecny = sprzetDoPoprawy(uid, blad);
    if (!obecny || !poprawiony || !sprawdzSprzet(*poprawiony, blad)) {
        return false;
    }
    const QString staryUid = obecny->uid();
    const QString nowyUid = poprawiony->uid();
    const bool nowaNaklejka = nowyUid != staryUid;
    if (const Sprzet* inny = znajdzSprzet(nowyUid); nowaNaklejka && inny) {
        if (blad) *blad = "naklejka " + nowyUid + " jest już na innym sprzęcie: " + inny->nazwa();
        return false;
    }
    poprawiony->ustawStan(obecny->stan());
    poprawiony->ustawOddzial(obecny->oddzial());
    poprawiony->ustawLokalizacje(obecny->lokalizacja());

    // Stary numer musi zostać: wskazują na niego dawne wypożyczenia, tu i na serwerze
    std::unique_ptr<Sprzet> stary;
    if (nowaNaklejka) {
        stary = KolejkaSync::sprzetZWiersza(KolejkaSync::wierszSprzetu(*obecny));
        stary->oznaczStaraNaklejke();
        stary = podmienSprzet(staryUid, std::move(stary));
    }
    std::unique_ptr<Sprzet> poprzedni = podmienSprzet(nowyUid, std::move(poprawiony));
    if (!m_repozytorium.zapiszSprzet(m_sprzet, blad)) {
        podmienSprzet(nowyUid, std::move(poprzedni));
        if (nowaNaklejka) podmienSprzet(staryUid, std::move(stary));
        return false;
    }
    if (nowaNaklejka) zglos("nowy_sprzet", nowyUid, {nowyUid});
    zglos("zmiana_stanu", staryUid, {staryUid});
    return true;
}

// ------------------------------------------------------------------ klient

bool Wypozyczalnia::sprawdzKlienta(QString& imie, QString& nazwisko, QString& telefon, bool grupa, QString* blad)
{
    for (QString* pole : {&imie, &nazwisko, &telefon}) {
        *pole = pole->replace(';', ' ').simplified();   // średnik rozdziela pola w pliku
    }
    if ((imie.isEmpty() && !grupa) || nazwisko.isEmpty()) {
        if (blad) *blad = grupa ? "podaj nazwę grupy" : "podaj imię i nazwisko";
        return false;
    }
    static const QRegularExpression wzorTelefonu("^\\+?[0-9 -]{9,}$");
    if (!telefon.isEmpty() && !wzorTelefonu.match(telefon).hasMatch()) {
        if (blad) *blad = "niepoprawny numer telefonu „" + telefon + "”";
        return false;
    }
    return true;
}

bool Wypozyczalnia::zapiszKlientow(std::vector<Klient> poprzedni, QString* blad)
{
    if (m_repozytorium.zapiszKlientow(m_klienci, blad)) {
        return true;
    }
    m_klienci = std::move(poprzedni);
    return false;
}

bool Wypozyczalnia::zmienKlienta(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon,
                                 QString* blad, const Klient::Dodatki* dodatki)
{
    Klient* klient = const_cast<Klient*>(znajdzKlienta(id));
    if (!klient) {
        if (blad) *blad = "nieznany klient " + id;
        return false;
    }
    QString i = imie;
    QString n = nazwisko;
    QString t = telefon;
    const Klient::Dodatki d = dodatki ? czysteDodatki(*dodatki) : klient->dodatki();
    if (!sprawdzKlienta(i, n, t, !d.opiekun.isEmpty(), blad)) {
        return false;
    }
    const std::vector<Klient> poprzedni = m_klienci;
    klient->ustawDodatki(d);
    klient->ustawImie(i);
    klient->ustawNazwisko(n);
    klient->ustawTelefon(t);
    if (!zapiszKlientow(poprzedni, blad)) {
        return false;
    }
    // Inne oddziały widzą dane klienta przy sprzęcie, którego jeszcze nie oddał
    for (const Wypozyczenie* w : otwarte()) {
        if (w->idKlienta() == id) zglos("zmiana_stanu", QString(), {}, w);
    }
    return true;
}

Klient::Dodatki Wypozyczalnia::czysteDodatki(Klient::Dodatki dodatki)
{
    for (QString* pole : {&dodatki.but, &dodatki.din, &dodatki.opiekun}) {
        *pole = pole->replace(';', ' ').simplified();   // średnik rozdziela pola w pliku
    }
    return dodatki;
}

bool Wypozyczalnia::polaczKlientow(const QString& idZostaje, const QString& idZnika, QString* blad)
{
    Klient* zostaje = const_cast<Klient*>(znajdzKlienta(idZostaje));
    const Klient* znajdowany = znajdzKlienta(idZnika);
    if (!zostaje || !znajdowany || zostaje == znajdowany) {
        if (blad) *blad = "wybierz dwóch różnych klientów";
        return false;
    }
    const Klient znika = *znajdowany;
    if (!zostaje->konto().isEmpty() && !znika.konto().isEmpty()) {
        if (blad) *blad = "obaj klienci mają konta na stronie, więc to mogą być różne osoby";
        return false;
    }
    const std::vector<Klient> poprzedniKlienci = m_klienci;
    const std::vector<Wypozyczenie> poprzednieWypozyczenia = m_wypozyczenia;

    if (zostaje->telefon().isEmpty()) zostaje->ustawTelefon(znika.telefon());
    if (zostaje->konto().isEmpty()) zostaje->ustawKonto(znika.konto());
    Klient::Dodatki d = zostaje->dodatki();
    if (d.wzrost == 0) d.wzrost = znika.dodatki().wzrost;
    if (d.but.isEmpty()) d.but = znika.dodatki().but;
    if (d.din.isEmpty()) d.din = znika.dodatki().din;
    zostaje->ustawDodatki(d);
    const QString id = zostaje->id();
    for (Wypozyczenie& w : m_wypozyczenia) {
        if (w.idKlienta() == znika.id()) w.ustawKlienta(id);
    }
    m_klienci.erase(std::remove_if(m_klienci.begin(), m_klienci.end(),
                                   [&znika](const Klient& k) { return k.id() == znika.id(); }), m_klienci.end());

    // Najpierw wypożyczenia: gdyby drugi zapis się nie udał, w plikach nadal jest klient, na którego wskazują
    if (!m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, blad) || !m_repozytorium.zapiszKlientow(m_klienci, blad)) {
        m_klienci = poprzedniKlienci;
        m_wypozyczenia = poprzednieWypozyczenia;
        m_repozytorium.zapiszWypozyczenia(m_wypozyczenia, nullptr);
        return false;
    }
    m_kroki.clear();
    for (const Wypozyczenie* w : otwarte()) {
        if (w->idKlienta() == id) zglos("zmiana_stanu", QString(), {}, w);
    }
    return true;
}

// ------------------------------------------------------------------ usuwanie danych

QMap<QString, QDate> Wypozyczalnia::terminyDanych() const
{
    QMap<QString, QDate> terminy;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const QDate termin = w.otwarte() ? BEZ_KONCA : QDate(w.koniec().year() + LATA_DANYCH, 12, 31);
        QDate& najpozniejszy = terminy[w.idKlienta()];
        najpozniejszy = std::max(najpozniejszy, termin);
    }
    return terminy;
}

const Klient* Wypozyczalnia::klientDoUsuniecia(const QString& id, QString* blad) const
{
    const Klient* klient = znajdzKlienta(id);
    if (!klient) {
        if (blad) *blad = "nieznany klient " + id;
        return nullptr;
    }
    const QDate termin = terminyDanych().value(klient->id());
    if (termin == BEZ_KONCA) {
        if (blad) *blad = "klient ma niezwrócony sprzęt";
        return nullptr;
    }
    if (termin >= m_zegar.dzis()) {
        if (blad) {
            *blad = "rozliczenia wypożyczeń trzeba trzymać do " + termin.toString("dd.MM.yyyy")
                    + ", potem program sam usunie dane tego klienta";
        }
        return nullptr;
    }
    return klient;
}

bool Wypozyczalnia::usunKlienta(const QString& id, QString* blad)
{
    const Klient* klient = klientDoUsuniecia(id, blad);
    if (!klient) {
        return false;
    }
    m_kroki.clear();   // cofnięty zwrot wskazywałby na nieistniejącą osobę
    const std::vector<Klient> poprzedni = m_klienci;
    const auto miejsce = m_klienci.begin() + (klient - m_klienci.data());
    if (terminyDanych().contains(klient->id())) {
        miejsce->usunDane();   // stare wypożyczenia muszą na coś wskazywać
    } else {
        m_klienci.erase(miejsce);
    }
    return zapiszKlientow(poprzedni, blad);
}

int Wypozyczalnia::usunStareDane(QString* blad)
{
    // Komputer z datą przestawioną w przyszłość skasowałby dane za wcześnie, a tego nie da się cofnąć.
    // Działająca wypożyczalnia ma jakieś wypożyczenie z ostatniego roku.
    const QDate dzis = m_zegar.dzis();
    const auto zOstatniegoRoku = [&dzis](const Wypozyczenie& w) { return w.dataOd() > dzis.addYears(-1); };
    if (std::none_of(m_wypozyczenia.begin(), m_wypozyczenia.end(), zOstatniegoRoku)) {
        return 0;
    }

    const std::vector<Klient> poprzedni = m_klienci;
    const QMap<QString, QDate> terminy = terminyDanych();
    int ile = 0;
    for (Klient& klient : m_klienci) {
        const QDate termin = terminy.value(klient.id());
        if (termin.isValid() && termin < dzis && !klient.usuniety()) {
            klient.usunDane();
            ++ile;
        }
    }
    return ile > 0 && zapiszKlientow(poprzedni, blad) ? ile : 0;
}
