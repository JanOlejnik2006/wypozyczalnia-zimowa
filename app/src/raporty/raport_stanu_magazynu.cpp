// RaportStanuMagazynu – ile sztuk każdego typu jest w jakim stanie.

#include "raporty/raporty.h"

#include <QMap>

#include "logika/wypozyczalnia.h"

namespace {

// Kolejność kolumn raportu
const StanSprzetu STANY[] = {
    StanSprzetu::Dostepny,  StanSprzetu::Wypozyczony, StanSprzetu::WTransporcie,
    StanSprzetu::WSerwisie, StanSprzetu::Uszkodzony,  StanSprzetu::Zgubiony,
};

QString zDuzejLitery(const QString& tekst)
{
    return tekst.left(1).toUpper() + tekst.mid(1);
}

// "typ | liczba w każdym stanie | razem"
Raport::Wiersz wiersz(const QString& nazwa, const QMap<StanSprzetu, int>& wgStanu)
{
    QStringList komorki{nazwa};
    int razem = 0;
    for (StanSprzetu stan : STANY) {
        komorki << QString::number(wgStanu.value(stan));
        razem += wgStanu.value(stan);
    }
    komorki << QString::number(razem);
    return Raport::Wiersz(komorki);
}

}  // namespace

QString RaportStanuMagazynu::tytul() const
{
    return "Stan magazynu";
}

QString RaportStanuMagazynu::nazwaPliku() const
{
    return "stan_magazynu";
}

QStringList RaportStanuMagazynu::naglowki() const
{
    QStringList nazwy{"Typ"};
    for (StanSprzetu stan : STANY) {
        nazwy << zDuzejLitery(stanDoWyswietlenia(stan));
    }
    return nazwy << "Razem";
}

std::vector<Raport::Wiersz> RaportStanuMagazynu::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    // Wszystkie typy z cennika – także te, których oddział teraz nie ma
    QMap<QString, QMap<StanSprzetu, int>> wgTypu;
    for (const QString& typ : wypozyczalnia.cennik().typy()) {
        wgTypu.insert(typ, {});
    }
    QMap<StanSprzetu, int> lacznie;
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        if (sztuka->lokalizacja() != wypozyczalnia.oddzial() || sztuka->staraNaklejka()) continue;
        wgTypu[sztuka->typ()][sztuka->stan()] += 1;
        lacznie[sztuka->stan()] += 1;
    }

    std::vector<Wiersz> wynik;
    for (auto typ = wgTypu.cbegin(); typ != wgTypu.cend(); ++typ) {
        wynik.push_back(wiersz(typ.key(), typ.value()));
    }
    wynik.push_back(wiersz("RAZEM", lacznie));
    return wynik;
}

QStringList RaportStanuMagazynu::podsumowanie(const Wypozyczalnia& wypozyczalnia) const
{
    int naMiejscu = 0;
    int dostepnych = 0;
    QStringList gdzieIndziej;
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        if (sztuka->staraNaklejka()) continue;
        if (sztuka->lokalizacja() == wypozyczalnia.oddzial()) {
            ++naMiejscu;
            if (sztuka->dostepny()) ++dostepnych;
        } else if (sztuka->oddzial() == wypozyczalnia.oddzial()) {
            gdzieIndziej << QString("  %1 (%2) – %3, %4").arg(sztuka->nazwa(), sztuka->uid(), sztuka->lokalizacja(),
                                                             stanDoWyswietlenia(sztuka->stan()));
        }
    }
    QStringList linie{QString("Sprzęt w oddziale: %1 szt., od razu do wypożyczenia: %2").arg(naMiejscu).arg(dostepnych)};
    if (!gdzieIndziej.isEmpty()) {
        linie << QString("Nasz sprzęt w innych oddziałach: %1 szt.").arg(gdzieIndziej.size());
        linie += gdzieIndziej;
    }
    return linie;
}
