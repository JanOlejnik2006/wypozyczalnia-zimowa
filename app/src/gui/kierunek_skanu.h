// Na który ekran trafia zeskanowany sprzęt, gdy otwarta zakładka sama nie obsługuje skanowania:
// wypożyczony → Zwrot, wolny → Wypożyczenie, reszta (serwis, transport…) → Sprzęt.
// Nieznany tag idzie na Zwrot, bo tylko tam program pyta serwer, czy to sprzęt z innego oddziału.

#pragma once

#include "gui/okno_glowne.h"

class Wypozyczalnia;

// pusty – na otwartym ekranie Wypożyczenie albo Zwrot nic jeszcze nie zaczęto, więc skan może przenieść na drugi
OknoGlowne::Ekran ekranDlaSkanu(const Wypozyczalnia& wypozyczalnia, const QString& uid,
                                OknoGlowne::Ekran otwarty, bool pusty);
