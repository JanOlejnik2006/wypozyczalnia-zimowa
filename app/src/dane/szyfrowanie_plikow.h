// Które kolumny plików zawierają dane osobowe i zamiana starych, czytelnych plików (także w kopiach) na zaszyfrowane.
// Same pola szyfrują RepozytoriumPlikowe i KolejkaSync przy każdym zapisie.

#pragma once

#include <QList>
#include <QString>

class Szyfr;

namespace SzyfrowaniePlikow {

QList<int> poufneKolumny(const QString& plik);   // numery kolumn od 0; pusta = w pliku nie ma danych osobowych

// Pierwsze zaszyfrowane pole z folderu danych, a gdy tam nie ma – z kopii; puste = nic nie jest zaszyfrowane.
// Po nim poznaje się, czy klucz pasuje.
QString probka(const QString& folderDanych);

// Szyfruje wszystko, co jeszcze jest czytelne, w folderze danych i w kopiach. Gotowych pól nie rusza, więc można wołać zawsze.
bool zaszyfrujStare(const QString& folderDanych, const Szyfr& szyfr, QString* blad = nullptr);

}  // namespace SzyfrowaniePlikow
