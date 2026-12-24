// Okienko, które samo przyjmuje skan (np. „Nowy sprzęt” wpisuje UID do pola). Gdy otwarte jest jakiekolwiek inne,
// okno główne pomija skan – ekran pod okienkiem nie może w tym czasie nic zmienić.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA i POLIMORFIZM – okno główne nie wie, które okienko dostaje skan.

#pragma once

#include <QString>

class OdbiorcaSkanu {
public:
    virtual ~OdbiorcaSkanu() = default;

    virtual bool przyjmijSkan(const QString& uid) = 0;   // false = ta naklejka tu nie pasuje
};
