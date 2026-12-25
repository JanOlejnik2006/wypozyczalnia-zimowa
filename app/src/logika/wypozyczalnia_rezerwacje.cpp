// Wypozyczalnia – rezerwacje i konta ze strony WWW: klient z konta, cena z rezerwacji, ostrzeżenia,
// że sprzęt jest potrzebny do rezerwacji.

#include "logika/wypozyczalnia.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "dane/repozytorium.h"
#include "logika/strategia_ceny.h"
#include "logika/zegar.h"

void Wypozyczalnia::ustawRezerwacje(const QList<Rezerwacja>& rezerwacje)
{
    m_rezerwacje = rezerwacje;
}

const QList<Rezerwacja>& Wypozyczalnia::rezerwacje() const
{
    return m_rezerwacje;
}

// ------------------------------------------------------------------ klient z konta na stronie

bool Wypozyczalnia::klientZKonta(const Klient& konto, QString* idKlienta, QString* blad)
{
    if (!moznaDodawac(blad)) {
        return false;
    }
    // Średnik rozdziela pola w pliku, a pusty wpis uszkodziłby plik z klientami
    const auto czyste = [](QString tekst) { return tekst.replace(';', ' ').simplified(); };
    const QString nazwisko = czyste(konto.nazwisko());
    if (nazwisko.isEmpty()) {
        if (blad) *blad = "brak danych klienta";
        return false;
    }
    if (konto.konto().isEmpty()) {   // rezerwacja przez telefon
        if (const Klient* znany = takiSamKlient(nazwisko, konto.telefon())) {
            if (idKlienta) *idKlienta = znany->id();
            return true;
        }
        return dodajKlienta(konto.imie(), nazwisko, konto.telefon(), idKlienta, blad);
    }
    // Najpierw po koncie, potem ta sama osoba, która dotąd wypożyczała bez konta
    auto klient = std::find_if(m_klienci.begin(), m_klienci.end(),
                               [&](const Klient& k) { return k.konto() == konto.konto(); });
    if (klient == m_klienci.end()) {
        klient = std::find_if(m_klienci.begin(), m_klienci.end(),
                              [&](const Klient& k) { return k.konto().isEmpty() && k.taSamaOsoba(konto); });
    }

    const std::vector<Klient> poprzedni = m_klienci;
    if (klient == m_klienci.end()) {
        m_klienci.emplace_back(noweIdKlienta(), QString(), QString(), QString());
        klient = std::prev(m_klienci.end());
    }
    klient->ustawImie(czyste(konto.imie()));
    klient->ustawNazwisko(nazwisko);
    klient->ustawTelefon(czyste(konto.telefon()));
    klient->ustawKonto(konto.konto());
    const QString id = klient->id();
    if (!zapiszKlientow(poprzedni, blad)) {
        return false;
    }
    if (idKlienta) *idKlienta = id;
    return true;
}

// ------------------------------------------------------------------ cena z rezerwacji

void Wypozyczalnia::zastosujRezerwacje(Wycena& wycena, const QStringList& uidy, int ile, const Rezerwacja& rezerwacja) const
{
    // Regulamin strony: cena z rezerwacji obowiązuje, gdy klient bierze to samo na tyle samo dni.
    // Gdy cennik w międzyczasie staniał, płaci mniej.
    std::vector<const Sprzet*> sztuki;
    for (const QString& uid : uidy) {
        if (const Sprzet* sztuka = znajdzSprzet(uid)) sztuki.push_back(sztuka);
    }
    if (ile != rezerwacja.liczbaDni() || qsizetype(sztuki.size()) != rezerwacja.pozycje().size()
        || !rezerwacja.brakujace(sztuki).isEmpty()) {
        return;
    }
    wycena.kaucja = std::min(wycena.kaucja, rezerwacja.kaucja());
    if (wycena.cena > rezerwacja.cena()) {
        // Różnica rozkłada się na sztuki proporcjonalnie, do pełnych groszy; reszta z zaokrągleń na ostatniej
        const double ulamek = rezerwacja.cena() / wycena.cena;
        double zostalo = rezerwacja.cena();
        for (auto cena = wycena.ceny.begin(); cena != wycena.ceny.end(); ++cena) {
            const bool ostatnia = std::next(cena) == wycena.ceny.end();
            *cena = std::round((ostatnia ? zostalo : *cena * ulamek) * 100.0) / 100.0;
            zostalo -= *cena;
        }
        wycena.cena = rezerwacja.cena();
    }
    wycena.razem = wycena.cena + wycena.kaucja;
}

Wypozyczalnia::Wycena Wypozyczalnia::wycenRezerwacje(const QList<Rezerwacja::Pozycja>& pozycje, const Cennik& cennik,
                                                     const QDate& od, int dni, QString* taryfa)
{
    // Cena zależy tylko od typu sprzętu, więc zamiast konkretnych sztuk wystarczą przykładowe (UID = numer pozycji)
    std::vector<std::unique_ptr<Sprzet>> przyklady;
    std::vector<const Sprzet*> sztuki;
    for (const Rezerwacja::Pozycja& p : pozycje) {
        przyklady.push_back(Sprzet::utworz(p.typ(), QString::number(przyklady.size()), p.opis()));
        sztuki.push_back(przyklady.back().get());
    }
    // Polimorfizm: ta sama wycena trzema taryfami, klient dostaje najtańszą
    const CenaDzienna dzienna(cennik);
    const CenaWeekendowa weekendowa(cennik);
    const CenaTygodniowa tygodniowa(cennik);
    Wycena najlepsza;
    QString klucz;
    for (const StrategiaCeny* strategia : {static_cast<const StrategiaCeny*>(&dzienna), static_cast<const StrategiaCeny*>(&weekendowa),
                                           static_cast<const StrategiaCeny*>(&tygodniowa)}) {
        if (!strategia->dostepna()) continue;
        const Wycena w = wycenZestaw(sztuki, cennik, *strategia, od, dni);
        if (!klucz.isEmpty() && w.cena >= najlepsza.cena) continue;
        najlepsza = w;
        klucz = strategia->klucz();
    }
    if (taryfa) *taryfa = klucz;
    return najlepsza;
}

// ------------------------------------------------------------------ czy starczy sprzętu

QList<QDate> Wypozyczalnia::odKiedyWolne(const Rezerwacja::Pozycja& pozycja, const QStringList& wydawane, const QDate& doDnia) const
{
    const QDate dzis = m_zegar.dzis();
    QList<QDate> odKiedy;
    for (const std::unique_ptr<Sprzet>& sztuka : m_sprzet) {
        if (sztuka->lokalizacja() != m_oddzial || !pozycja.pasuje(*sztuka)) continue;
        if (wydawane.contains(sztuka->uid())) {
            odKiedy << doDnia.addDays(1);
        } else if (sztuka->dostepny()) {
            odKiedy << dzis;
        } else if (const Wypozyczenie* w = wypozyczenieSprzetu(sztuka->uid()); w && w->termin().date() >= dzis) {
            odKiedy << w->termin().date().addDays(1);
        }
    }
    return odKiedy;
}

QList<int> Wypozyczalnia::wolneWDniach(const Rezerwacja::Pozycja& pozycja, const QDate& od, int dni, const QString& pomin) const
{
    const QList<QDate> odKiedy = odKiedyWolne(pozycja, {}, {});
    QList<int> wynik;
    for (int i = 0; i < dni; ++i) {
        const QDate dzien = od.addDays(i);
        qsizetype wolne = std::count_if(odKiedy.begin(), odKiedy.end(), [&dzien](const QDate& kiedy) { return kiedy <= dzien; });
        for (const Rezerwacja& r : m_rezerwacje) {
            if (r.id() != pomin && r.dataOd() <= dzien && r.dataDo() >= dzien) wolne -= r.pozycje().count(pozycja);
        }
        wynik << int(wolne);
    }
    return wynik;
}

QList<Rezerwacja::Pozycja> Wypozyczalnia::rodzajeIRozmiary() const
{
    QList<Rezerwacja::Pozycja> wynik;
    for (const std::unique_ptr<Sprzet>& s : m_sprzet) {
        if (s->staraNaklejka() || s->stan() == StanSprzetu::Zgubiony || s->lokalizacja() != m_oddzial) continue;
        const Rezerwacja::Pozycja p = Rezerwacja::pozycjaSprzetu(*s);
        if (Rezerwacja::znanyRodzaj(p.rodzaj) && !p.rozmiar.isEmpty() && !wynik.contains(p)) wynik << p;
    }
    std::sort(wynik.begin(), wynik.end(), [](const Rezerwacja::Pozycja& a, const Rezerwacja::Pozycja& b) {
        if (a.rodzaj != b.rodzaj) return a.rodzaj < b.rodzaj;
        static const QStringList LITERY{"XXS", "XS", "S", "M", "L", "XL", "XXL"};   // kaski
        const auto miara = [](const QString& r) { return LITERY.contains(r) ? double(LITERY.indexOf(r)) : r.toDouble(); };
        return miara(a.rozmiar) < miara(b.rozmiar);
    });
    return wynik;
}

QStringList Wypozyczalnia::zagrozoneRezerwacje(const QStringList& wydawane, const QDate& doDnia, const QString& pomin) const
{
    QList<Rezerwacja::Pozycja> sprawdzane;   // rodzaje i rozmiary, bez powtórzeń
    const auto dopisz = [&sprawdzane](const Rezerwacja::Pozycja& p) {
        if (!sprawdzane.contains(p)) sprawdzane.append(p);
    };
    for (const QString& uid : wydawane) {
        if (const Sprzet* sztuka = znajdzSprzet(uid)) dopisz(Rezerwacja::pozycjaSprzetu(*sztuka));
    }
    if (wydawane.isEmpty()) {
        for (const Rezerwacja& r : m_rezerwacje) {
            for (const Rezerwacja::Pozycja& p : r.pozycje()) dopisz(p);
        }
    }

    QStringList wynik;
    for (const Rezerwacja::Pozycja& p : std::as_const(sprawdzane)) {
        const QList<QDate> odKiedy = odKiedyWolne(p, wydawane, doDnia);
        // Sprzęt należy się w kolejności rezerwowania: starsze rezerwacje mają pierwszeństwo
        for (const Rezerwacja& r : m_rezerwacje) {
            if (r.id() == pomin || wynik.contains(r.id()) || !r.pozycje().contains(p)) continue;
            for (QDate dzien = r.dataOd(); dzien <= r.dataDo(); dzien = dzien.addDays(1)) {
                qsizetype potrzeba = 0;
                for (const Rezerwacja& inna : m_rezerwacje) {
                    if (inna.id() != pomin && inna.id() <= r.id() && inna.dataOd() <= dzien && inna.dataDo() >= dzien) {
                        potrzeba += inna.pozycje().count(p);
                    }
                }
                const auto jest = std::count_if(odKiedy.begin(), odKiedy.end(), [dzien](const QDate& od) { return od <= dzien; });
                if (potrzeba > jest) {
                    wynik << r.id();
                    break;
                }
            }
        }
    }
    return wynik;
}
