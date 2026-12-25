#include "logika/dobor.h"

#include <algorithm>
#include <cmath>

#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

std::pair<int, int> Dobor::dlugosc(const QString& rodzaj, int wzrost)
{
    const auto cm = [wzrost](double ulamek) { return int(std::lround(wzrost * ulamek)); };
    if (rodzaj == "narty") return {wzrost - 15, wzrost - 5};
    if (rodzaj == "snowboard") return {cm(0.85), cm(0.90)};
    if (rodzaj == "kijki") return {cm(0.68), cm(0.72)};
    return {0, 0};
}

double Dobor::butZeStopy(double stopaCm)
{
    return std::round(2.0 * (1.5 * stopaCm + 1.5)) / 2.0;   // środek przedziału ze strony, co pół numeru
}

std::vector<const Sprzet*> Dobor::wolne(const Wypozyczalnia& wypozyczalnia, const QString& rodzaj, double miara)
{
    const bool buty = rodzaj.startsWith("buty");
    const std::pair<int, int> zakres = buty ? std::pair<int, int>() : dlugosc(rodzaj, int(miara));
    const double najlepszy = buty ? miara : (zakres.first + zakres.second) / 2.0;
    const double od = buty ? miara - 0.5 : zakres.first;
    const double ile = buty ? miara + 0.5 : zakres.second;
    std::vector<std::pair<double, const Sprzet*>> pasujace;
    for (const std::unique_ptr<Sprzet>& s : wypozyczalnia.sprzet()) {
        const Rezerwacja::Pozycja p = Rezerwacja::pozycjaSprzetu(*s);
        const double rozmiar = p.rozmiar.toDouble();
        if (p.rodzaj != rodzaj || rozmiar < od || rozmiar > ile || !wypozyczalnia.sprzetDoWypozyczenia(s->uid())
            || !wypozyczalnia.zaplecze().dlaKogo(s->uid()).isEmpty()) continue;
        pasujace.emplace_back(std::abs(rozmiar - najlepszy), s.get());
    }
    std::stable_sort(pasujace.begin(), pasujace.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<const Sprzet*> wynik;
    for (const auto& [odleglosc, sztuka] : pasujace) wynik.push_back(sztuka);
    return wynik;
}
