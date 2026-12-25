// Ustawienia tego stanowiska: wielkość liter, jasny albo ciemny motyw, położenie okna i szerokości kolumn.
// Plik dane/okno.ini – nie trafia ani do kopii danych, ani na serwer.

#pragma once

#include <QString>

class QSettings;
class QTableWidget;

namespace Wyglad {

enum class Motyw { Systemowy, Jasny, Ciemny };

QSettings& ustawienia();

void zastosuj();                      // litery i motyw z pliku; wołać po utworzeniu QApplication
int powiekszenie();                   // procent: 100, 120, 140
void ustawPowiekszenie(int procent);
Motyw motyw();
void ustawMotyw(Motyw motyw);

// Po wypełnieniu tabeli: szerokości takie, jak ustawił pracownik, a dopóki nic nie ruszał – dopasowane do treści.
// rozciagana – kolumna, która zajmuje resztę miejsca
void dopasujKolumny(QTableWidget* tabela, const QString& nazwa, int rozciagana);
void zapomnijKolumny();

}  // namespace Wyglad
