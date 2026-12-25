// RaportNieuzywanych, RaportBrakow, RaportPracownikow, RaportKasy.

#include "raporty/raporty.h"

#include <algorithm>

#include <QMap>
#include <QSet>

#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

namespace {

QString kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

bool naMiejscu(const Wypozyczalnia& wypozyczalnia, const Sprzet& sztuka)
{
    return !sztuka.staraNaklejka() && sztuka.stan() != StanSprzetu::Zgubiony && sztuka.lokalizacja() == wypozyczalnia.oddzial();
}

}  // namespace

// ------------------------------------------------------------------ RaportNieuzywanych

QString RaportNieuzywanych::tytul() const
{
    return "Czego nikt nie bierze";
}

QString RaportNieuzywanych::nazwaPliku() const
{
    return "nieuzywany";
}

bool RaportNieuzywanych::maOkres() const
{
    return true;
}

QStringList RaportNieuzywanych::naglowki() const
{
    return {"Sprzęt", "Typ", "Cechy", "UID", "Ostatnio wypożyczony", "Stan"};
}

std::vector<Raport::Wiersz> RaportNieuzywanych::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    QMap<QString, QDate> ostatnio;
    QSet<QString> brane;   // w wybranym okresie
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (w.cofniete()) continue;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            ostatnio[p.uid()] = std::max(ostatnio.value(p.uid(), w.dataOd()), w.dataOd());
            if (wOkresie(w.dataOd()) || (w.otwarte() && !p.zwrocona())) brane.insert(p.uid());
        }
    }
    std::vector<const Sprzet*> lezace;
    for (const std::unique_ptr<Sprzet>& s : wypozyczalnia.sprzet()) {
        if (naMiejscu(wypozyczalnia, *s) && !brane.contains(s->uid())) lezace.push_back(s.get());
    }
    // Najpierw nigdy niewypożyczone (nieważna data jest najmniejsza), potem od najdawniejszych
    std::stable_sort(lezace.begin(), lezace.end(), [&ostatnio](const Sprzet* a, const Sprzet* b) {
        return ostatnio.value(a->uid()) < ostatnio.value(b->uid());
    });
    std::vector<Wiersz> wynik;
    for (const Sprzet* s : lezace) {
        const QDate kiedy = ostatnio.value(s->uid());
        wynik.emplace_back(QStringList{s->nazwa(), s->typ(), s->opisCech(), s->uid(), kiedy.isValid() ? kiedy.toString("dd.MM.yyyy") : "nigdy",
                                       stanDoWyswietlenia(s->stan())});
    }
    return wynik;
}

// ------------------------------------------------------------------ RaportBrakow

QString RaportBrakow::tytul() const
{
    return "Jakich rozmiarów brakuje";
}

QString RaportBrakow::nazwaPliku() const
{
    return "brakujace_rozmiary";
}

bool RaportBrakow::maOkres() const
{
    return true;
}

QStringList RaportBrakow::naglowki() const
{
    return {"Sprzęt", "Sztuk", "Dni bez wolnej sztuki", "Zajęte średnio [%]"};
}

std::vector<Raport::Wiersz> RaportBrakow::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    const QDate dzis = wypozyczalnia.zegar().dzis();
    const QDate koniec = doDnia().isValid() ? std::min(doDnia(), dzis) : dzis;
    QDate poczatek = od();
    if (!poczatek.isValid()) {
        poczatek = koniec;
        for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) poczatek = std::min(poczatek, w.dataOd());
    }
    if (poczatek > koniec) return {};

    struct Rozmiar {
        QString opis;
        int sztuk = 0;
        QMap<QDate, QSet<QString>> zajete;   // dzień → UID sztuk u klientów
        qsizetype zajetychDni = 0;
        int dniBezWolnej = 0;
    };
    QMap<QString, Rozmiar> rozmiary;
    QMap<QString, QString> opisSztuki;
    for (const std::unique_ptr<Sprzet>& s : wypozyczalnia.sprzet()) {
        if (!naMiejscu(wypozyczalnia, *s)) continue;
        const QString opis = Rezerwacja::pozycjaSprzetu(*s).opis();
        opisSztuki.insert(s->uid(), opis);
        rozmiary[opis].opis = opis;
        ++rozmiary[opis].sztuk;
    }
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (w.cofniete() || w.godziny() > 0) continue;   // na godziny sprzęt wraca tego samego dnia
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            const auto opis = opisSztuki.constFind(p.uid());
            if (opis == opisSztuki.cend()) continue;
            const QDate doKiedy = std::min(p.zwrocona() ? p.dataZwrotu() : dzis, koniec);
            for (QDate d = std::max(w.dataOd(), poczatek); d <= doKiedy; d = d.addDays(1)) rozmiary[*opis].zajete[d].insert(p.uid());
        }
    }
    std::vector<Rozmiar> lista;
    for (Rozmiar r : std::as_const(rozmiary)) {
        for (const QSet<QString>& uidy : std::as_const(r.zajete)) {
            r.zajetychDni += uidy.size();
            if (uidy.size() >= r.sztuk) ++r.dniBezWolnej;
        }
        if (r.zajetychDni > 0) lista.push_back(r);
    }
    const double dni = double(poczatek.daysTo(koniec) + 1);
    std::stable_sort(lista.begin(), lista.end(), [](const Rozmiar& a, const Rozmiar& b) {
        if (a.dniBezWolnej != b.dniBezWolnej) return a.dniBezWolnej > b.dniBezWolnej;
        return double(a.zajetychDni) / a.sztuk > double(b.zajetychDni) / b.sztuk;
    });
    std::vector<Wiersz> wynik;
    for (const Rozmiar& r : lista) {
        wynik.emplace_back(QStringList{r.opis, QString::number(r.sztuk), QString::number(r.dniBezWolnej),
                                       QString::number(qRound(100.0 * double(r.zajetychDni) / (r.sztuk * dni)))});
    }
    return wynik;
}

QStringList RaportBrakow::podsumowanie(const Wypozyczalnia&) const
{
    return {"Dni bez wolnej sztuki: wszystkie sztuki tego rozmiaru były u klientów (wypożyczenia na godziny się nie liczą).",
            "Im wyżej na liście, tym bardziej warto dokupić."};
}

// ------------------------------------------------------------------ RaportPracownikow

QString RaportPracownikow::tytul() const
{
    return "Kto ile obsłużył";
}

QString RaportPracownikow::nazwaPliku() const
{
    return "pracownicy";
}

bool RaportPracownikow::maOkres() const
{
    return true;
}

QStringList RaportPracownikow::naglowki() const
{
    return {"Pracownik", "Wypożyczeń", "Wydanych sztuk", "Przyjętych zwrotów", "Za wypożyczenia [zł]"};
}

std::vector<Raport::Wiersz> RaportPracownikow::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    struct Wynik {
        int wypozyczen = 0;
        int sztuk = 0;
        int zwrotow = 0;
        double kwota = 0.0;
    };
    QMap<QString, Wynik> wyniki;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (w.cofniete()) continue;
        if (wOkresie(w.dataOd())) {
            Wynik& wydal = wyniki[w.pracownik()];
            ++wydal.wypozyczen;
            wydal.kwota += w.sumaCen();
            for (const Wypozyczenie::Pozycja& p : w.pozycje()) wydal.sztuk += p.wymieniona() ? 0 : 1;
        }
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            if (p.zwrocona() && !p.wymieniona() && wOkresie(p.dataZwrotu())) ++wyniki[p.pracownikZwrotu()].zwrotow;
        }
    }
    std::vector<Wiersz> wynik;
    for (auto w = wyniki.cbegin(); w != wyniki.cend(); ++w) {
        wynik.emplace_back(QStringList{w.key().isEmpty() ? "(nie zapisano)" : wypozyczalnia.zaplecze().nazwaPracownika(w.key()),
                                       QString::number(w->wypozyczen), QString::number(w->sztuk), QString::number(w->zwrotow), kwota(w->kwota)});
    }
    return wynik;
}

// ------------------------------------------------------------------ RaportKasy

QString RaportKasy::tytul() const
{
    return "Zamknięcia dnia";
}

QString RaportKasy::nazwaPliku() const
{
    return "zamkniecia_dnia";
}

bool RaportKasy::maOkres() const
{
    return true;
}

QStringList RaportKasy::naglowki() const
{
    return {"Kiedy", "Pracownik", "Na start [zł]", "Gotówka [zł]", "Karta [zł]", "Powinno być [zł]", "Było [zł]", "Różnica [zł]"};
}

std::vector<Raport::Wiersz> RaportKasy::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    std::vector<Wiersz> wynik;
    for (const Zaplecze::Kasa& k : wypozyczalnia.zaplecze().zamkniecia()) {
        if (!wOkresie(k.czas.date())) continue;
        wynik.emplace_back(QStringList{k.czas.toString("dd.MM.yyyy HH:mm"), wypozyczalnia.zaplecze().nazwaPracownika(k.pracownik), kwota(k.naStart),
                                       kwota(k.gotowka), kwota(k.karta), kwota(k.powinno()), kwota(k.jest), kwota(k.roznica())});
    }
    return wynik;
}
