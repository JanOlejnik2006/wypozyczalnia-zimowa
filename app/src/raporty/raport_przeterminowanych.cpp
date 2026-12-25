// RaportPrzeterminowanych – otwarte wypożyczenia po terminie, z karą naliczoną do dziś.
// Pozostałe raporty: raporty.cpp (Mateusz).

#include "raporty/raporty.h"

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

QString kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

// Kara za spóźnienie niezwróconych sztuk, gdyby oddano je teraz
double karaDoDzis(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& w)
{
    double kara = 0.0;
    for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
        if (!p.zwrocona()) kara += wypozyczalnia.kosztZwrotu(p.uid(), StanSprzetu::Dostepny).karaSpoznienie;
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
    return {"Wypożyczenie", "Klient", "Telefon", "Termin", "Spóźnienie", "Sprzęt", "Kara [zł]"};
}

std::vector<Raport::Wiersz> RaportPrzeterminowanych::wiersze(const Wypozyczalnia& wypozyczalnia) const
{
    const QDateTime teraz = wypozyczalnia.zegar().teraz();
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
            w->opisTerminu(),
            w->opisSpoznienia(teraz),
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
