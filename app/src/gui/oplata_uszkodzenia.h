// Pytanie o opłatę za uszkodzony sprzęt – wspólne dla zwrotu u siebie i z innego oddziału.

#pragma once

#include <QString>

class QWidget;

// Domyślnie kwota z cennika; niższa, gdy naprawa kosztuje mniej (tak obiecuje regulamin). false = anulowano
bool zapytajOOplate(QWidget* rodzic, const QString& nazwaSprzetu, double zCennika, double& oplata);
