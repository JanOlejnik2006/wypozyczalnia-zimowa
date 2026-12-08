// RaportWypozyczen i RaportPrzychodu.
// RaportPrzeterminowanych: raport_przeterminowanych.cpp (Jan).

#include "raporty/raporty.h"

#include <algorithm>

#include "logika/wypozyczalnia.h"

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
            w->dataDo().toString("dd.MM.yyyy"),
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

QStringList RaportPrzychodu::naglowki() const
{
    return {"Data", "Wypożyczenie", "Klient", "Status", "Wypożyczenie [zł]", "Kary [zł]", "Razem [zł]"};
}

std::vector<Raport::Wiersz> RaportPrzychodu::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    // Od najstarszego wypożyczenia
    std::vector<const Wypozyczenie*> lista;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        lista.push_back(&w);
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
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        ceny += w.sumaCen();
        kary += w.sumaKar();
    }
    return {
        QString("Wypożyczeń: %1").arg(wypozyczalnia.wypozyczenia().size()),
        "Za wypożyczenia: " + kwota(ceny) + " zł",
        "Kary: " + kwota(kary) + " zł",
        "Przychód razem: " + kwota(ceny + kary) + " zł",
    };
}
