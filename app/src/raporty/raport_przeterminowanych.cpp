// RaportPrzeterminowanych – otwarte wypożyczenia po terminie, z karą naliczoną do dziś.
// Pozostałe raporty: raporty.cpp (Mateusz).

#include "raporty/raporty.h"

#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

QString kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

// Kara za spóźnienie niezwróconych sztuk, gdyby oddano je dziś
double karaDoDzis(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& w)
{
    const int dni = w.dniSpoznienia(wypozyczalnia.zegar().dzis());
    double kara = 0.0;
    for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
        const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(p.uid());
        if (!p.zwrocona() && sztuka) {
            kara += wypozyczalnia.strategia().karaZaSpoznienie(*sztuka, dni);
        }
    }
    return kara;
}

}  // namespace

QString RaportPrzeterminowanych::tytul() const
{
    return "Przeterminowane wypożyczenia";
}

QString RaportPrzeterminowanych::nazwaPliku() const
{
    return "przeterminowane";
}

QStringList RaportPrzeterminowanych::naglowki() const
{
    return {"Wypożyczenie", "Klient", "Telefon", "Termin", "Dni spóźnienia", "Sprzęt", "Kara [zł]"};
}

std::vector<Raport::Wiersz> RaportPrzeterminowanych::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    const QDate dzis = wypozyczalnia.zegar().dzis();
    std::vector<Wiersz> wynik;
    for (const Wypozyczenie* w : wypozyczalnia.przeterminowane()) {
        const Klient* klient = wypozyczalnia.znajdzKlienta(w->idKlienta());

        QStringList sprzet;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            if (p.zwrocona()) continue;
            const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(p.uid());
            sprzet.append(sztuka ? sztuka->nazwa() : p.uid());
        }

        wynik.emplace_back(QStringList{
            w->id(),
            klient ? klient->pelneNazwisko() : w->idKlienta(),
            klient ? klient->telefon() : QString(),
            w->dataDo().toString("dd.MM.yyyy"),
            QString::number(w->dniSpoznienia(dzis)),
            sprzet.join(", "),
            kwota(karaDoDzis(wypozyczalnia, *w)),
        });
    }
    return wynik;
}

QStringList RaportPrzeterminowanych::podsumowanie(const Wypozyczalnia& wypozyczalnia) const
{
    double suma = 0.0;
    const std::vector<const Wypozyczenie*> lista = wypozyczalnia.przeterminowane();
    for (const Wypozyczenie* w : lista) {
        suma += karaDoDzis(wypozyczalnia, *w);
    }
    return {
        QString("Przeterminowanych wypożyczeń: %1").arg(lista.size()),
        "Naliczone kary do dziś: " + kwota(suma) + " zł",
    };
}
