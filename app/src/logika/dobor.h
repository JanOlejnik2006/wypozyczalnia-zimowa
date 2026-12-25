// Dobór rozmiaru do miar klienta – te same reguły, co na stronie WWW (www/strona/strona.js).
// To podpowiedź; ostatecznie sprzęt dobiera i wiązania ustawia obsługa.

#pragma once

#include <QString>
#include <utility>
#include <vector>

class Sprzet;
class Wypozyczalnia;

namespace Dobor {

// Od jakiej do jakiej długości w cm: narty, snowboard albo kijki; inny rodzaj = {0, 0}
std::pair<int, int> dlugosc(const QString& rodzaj, int wzrost);
double butZeStopy(double stopaCm);   // np. 27 cm → 42

// Wolne sztuki tego rodzaju, od najlepiej pasującej. miara: wzrost w cm albo rozmiar buta
std::vector<const Sprzet*> wolne(const Wypozyczalnia& wypozyczalnia, const QString& rodzaj, double miara);

}  // namespace Dobor
