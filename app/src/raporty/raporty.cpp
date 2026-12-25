// RaportWypozyczen, RaportPrzychodu i RaportPopularnosci.
// RaportPrzeterminowanych: raport_przeterminowanych.cpp (Jan), pozostałe: raporty_obslugi.cpp.

#include "raporty/raporty.h"

#include <algorithm>

#include <QLocale>
#include <QMap>

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

QString kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

QString klientWypozyczenia(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& w)
{
    const Klient* klient = wypozyczalnia.znajdzKlienta(w.idKlienta());
    return klient ? klient->pelneNazwisko() : w.idKlienta();
}

// Ceny i kary z wypożyczeń zaczętych w tych dniach
double przychod(const Wypozyczalnia& wypozyczalnia, const QDate& od, const QDate& doDnia)
{
    double suma = 0.0;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (!w.cofniete() && w.dataOd() >= od && w.dataOd() <= doDnia) suma += w.sumaCen() + w.sumaKar();
    }
    return suma;
}

// Ile razy wypożyczono i ile to przyniosło (cena + kary)
struct Wynik {
    QString nazwa;       // nazwa sztuki albo typ sprzętu
    QString uid;         // pusty dla typu
    QString typ;
    int wypozyczen = 0;
    double przychod = 0.0;
};

// Od najpopularniejszych; przy tej samej liczbie – wg przychodu, potem alfabetycznie
void posortuj(std::vector<Wynik>& wyniki)
{
    std::sort(wyniki.begin(), wyniki.end(), [](const Wynik& a, const Wynik& b) {
        if (a.wypozyczen != b.wypozyczen) return a.wypozyczen > b.wypozyczen;
        if (a.przychod != b.przychod) return a.przychod > b.przychod;
        if (a.nazwa != b.nazwa) return a.nazwa < b.nazwa;
        return a.uid < b.uid;
    });
}

// Wyniki każdej sztuki, także tych ani razu niewypożyczonych
std::vector<Wynik> popularnoscSztuk(const Wypozyczalnia& wypozyczalnia)
{
    QMap<QString, Wynik> wgUid;
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        wgUid.insert(sztuka->uid(), {sztuka->nazwa(), sztuka->uid(), sztuka->typ(), 0, 0.0});
    }
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (w.cofniete()) continue;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            const auto wynik = wgUid.find(p.uid());
            if (wynik == wgUid.end()) continue;
            wynik->wypozyczen += 1;
            wynik->przychod += p.cena() + p.kara();
        }
    }
    // Stary numer po wymianie naklejki – tylko gdy coś na niego wypożyczono
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        if (sztuka->staraNaklejka() && wgUid.value(sztuka->uid()).wypozyczen == 0) wgUid.remove(sztuka->uid());
    }
    std::vector<Wynik> wyniki(wgUid.cbegin(), wgUid.cend());
    posortuj(wyniki);
    return wyniki;
}

}  // namespace

// ------------------------------------------------------------------ RaportWypozyczen

QString RaportWypozyczen::tytul() const
{
    return "Aktualne wypożyczenia";
}

QString RaportWypozyczen::nazwaPliku() const
{
    return "wypozyczenia";
}

QStringList RaportWypozyczen::naglowki() const
{
    return {"Wypożyczenie", "Klient", "Telefon", "Od", "Do", "Sprzęt", "Kaucja [zł]"};
}

std::vector<Raport::Wiersz> RaportWypozyczen::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    std::vector<Wiersz> wynik;
    for (const Wypozyczenie* w : wypozyczalnia.otwarte()) {
        const Klient* klient = wypozyczalnia.znajdzKlienta(w->idKlienta());

        QStringList sprzet;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            if (p.zwrocona()) continue;
            const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(p.uid());
            sprzet.append(sztuka ? sztuka->nazwa() : p.uid());
        }

        wynik.emplace_back(QStringList{
            w->id(),
            klientWypozyczenia(wypozyczalnia, *w),
            klient ? klient->telefon() : QString(),
            w->dataOd().toString("dd.MM.yyyy"),
            w->opisTerminu(),
            sprzet.join(", "),
            kwota(w->kaucja()),
        });
    }
    return wynik;
}

// ------------------------------------------------------------------ RaportPrzychodu

QString RaportPrzychodu::tytul() const
{
    return "Przychód";
}

QString RaportPrzychodu::nazwaPliku() const
{
    return "przychod";
}

bool RaportPrzychodu::maOkres() const
{
    return true;
}

QStringList RaportPrzychodu::naglowki() const
{
    return {"Data", "Wypożyczenie", "Klient", "Status", "Wypożyczenie [zł]", "Kary [zł]", "Razem [zł]"};
}

std::vector<Raport::Wiersz> RaportPrzychodu::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    // Od najstarszego wypożyczenia
    std::vector<const Wypozyczenie*> lista;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (!w.cofniete() && wOkresie(w.dataOd())) lista.push_back(&w);
    }
    std::stable_sort(lista.begin(), lista.end(), [](const Wypozyczenie* a, const Wypozyczenie* b) {
        return a->dataOd() < b->dataOd();
    });

    std::vector<Wiersz> wynik;
    for (const Wypozyczenie* w : lista) {
        wynik.emplace_back(QStringList{
            w->dataOd().toString("dd.MM.yyyy"),
            w->id(),
            klientWypozyczenia(wypozyczalnia, *w),
            w->otwarte() ? "otwarte" : "zamknięte",
            kwota(w->sumaCen()),
            kwota(w->sumaKar()),
            kwota(w->sumaCen() + w->sumaKar()),
        });
    }
    return wynik;
}

QStringList RaportPrzychodu::podsumowanie(const Wypozyczalnia& wypozyczalnia) const
{
    double ceny = 0.0;
    double kary = 0.0;
    int ile = 0;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        if (w.cofniete() || !wOkresie(w.dataOd())) continue;
        ++ile;
        ceny += w.sumaCen();
        kary += w.sumaKar();
    }
    QStringList linie{
        QString("Wypożyczeń: %1").arg(ile),
        "Za wypożyczenia: " + kwota(ceny) + " zł",
        "Kary: " + kwota(kary) + " zł",
        "Przychód razem: " + kwota(ceny + kary) + " zł",
    };
    if (od().isValid() && doDnia() >= od()) {
        // Do tygodnia – te same dni tygodnia wcześniej, dłużej – tyle samo dni tuż przed okresem
        const int dni = int(od().daysTo(doDnia())) + 1;
        const int wstecz = dni <= 7 ? 7 : dni;
        const QDate stareOd = od().addDays(-wstecz);
        const QDate stareDo = doDnia().addDays(-wstecz);
        const double przedtem = przychod(wypozyczalnia, stareOd, stareDo);
        const double teraz = ceny + kary;
        const QString okres = stareOd == stareDo ? stareOd.toString("dd.MM") : stareOd.toString("dd.MM") + " – " + stareDo.toString("dd.MM");
        linie << QString("Poprzednio (%1): %2 zł").arg(okres, kwota(przedtem)) + (przedtem <= 0 ? QString()
                     : QString(", teraz %1%").arg(QString::asprintf("%+.0f", (teraz - przedtem) / przedtem * 100.0)));
    }
    return linie;
}

std::vector<Raport::Slupek> RaportPrzychodu::wykres(const Wypozyczalnia& wypozyczalnia) const
{
    QDate pierwszy = od();
    if (!pierwszy.isValid()) {
        for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
            if (!w.cofniete() && (!pierwszy.isValid() || w.dataOd() < pierwszy)) pierwszy = w.dataOd();
        }
    }
    const QDate ostatni = doDnia().isValid() ? doDnia() : wypozyczalnia.zegar().dzis();
    if (!pierwszy.isValid() || pierwszy > ostatni) return {};

    const QLocale polski(QLocale::Polish);
    const qint64 dni = pierwszy.daysTo(ostatni) + 1;
    std::vector<Slupek> slupki;
    for (QDate start = pierwszy; start <= ostatni;) {
        QDate nastepny = start.addDays(1);
        QString etykieta = start.toString("d.MM");
        QString opis = polski.toString(start, "dddd, d MMMM");
        if (dni > 26 * 7) {
            nastepny = QDate(start.year(), start.month(), 1).addMonths(1);
            etykieta = start.toString("MM.yyyy");
            opis = polski.standaloneMonthName(start.month()) + start.toString(" yyyy");
        } else if (dni > 31) {
            nastepny = start.addDays(8 - start.dayOfWeek());   // do niedzieli
            opis = "tydzień " + start.toString("d.MM") + " – " + std::min(nastepny.addDays(-1), ostatni).toString("d.MM");
        }
        slupki.push_back({etykieta, opis, przychod(wypozyczalnia, start, std::min(nastepny.addDays(-1), ostatni))});
        start = nastepny;
    }
    return slupki;
}

// ------------------------------------------------------------------ RaportPopularnosci

QString RaportPopularnosci::tytul() const
{
    return "Najpopularniejszy sprzęt";
}

QString RaportPopularnosci::nazwaPliku() const
{
    return "popularnosc";
}

QStringList RaportPopularnosci::naglowki() const
{
    return {"Miejsce", "Sprzęt", "Typ", "UID", "Wypożyczeń", "Przychód [zł]"};
}

std::vector<Raport::Wiersz> RaportPopularnosci::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    std::vector<Wiersz> wynik;
    for (const Wynik& w : popularnoscSztuk(wypozyczalnia)) {
        wynik.emplace_back(QStringList{
            QString::number(wynik.size() + 1),
            w.nazwa,
            w.typ,
            w.uid,
            QString::number(w.wypozyczen),
            kwota(w.przychod),
        });
    }
    return wynik;
}

QStringList RaportPopularnosci::podsumowanie(const Wypozyczalnia& wypozyczalnia) const
{
    QMap<QString, Wynik> wgTypu;
    for (const Wynik& w : popularnoscSztuk(wypozyczalnia)) {
        Wynik& typ = wgTypu[w.typ];
        typ.nazwa = w.typ;
        typ.wypozyczen += w.wypozyczen;
        typ.przychod += w.przychod;
    }
    std::vector<Wynik> typy(wgTypu.cbegin(), wgTypu.cend());
    posortuj(typy);

    QStringList linie{"Typy sprzętu od najpopularniejszego (liczba wypożyczonych sztuk, przychód):"};
    for (const Wynik& t : typy) {
        linie << QString("  %1: %2, %3 zł").arg(t.nazwa).arg(t.wypozyczen).arg(kwota(t.przychod));
    }
    return linie;
}
