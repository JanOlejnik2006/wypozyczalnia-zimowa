// Odkładanie sprzętu do rezerwacji: zeskanowana sztuka, która do niej pasuje, czeka na klienta. Przy wydaniu cała
// lista wypełnia się sama, a innemu klientowi program tej sztuki nie wyda.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE I POLIMORFIZM – OdbiorcaSkanu.

#pragma once

#include <QDialog>

#include "gui/odbiorca_skanu.h"
#include "model/rezerwacja.h"

class QLabel;
class QTableWidget;
class Wypozyczalnia;

class OknoOdkladania : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    OknoOdkladania(const Wypozyczalnia& wypozyczalnia, const Rezerwacja& rezerwacja, QWidget* rodzic = nullptr);

    bool przyjmijSkan(const QString& uid) override;

private:
    std::vector<const Sprzet*> odlozone() const;
    void pokaz();
    void napisz(const QString& tekst, bool blad);

    const Wypozyczalnia& m_wypozyczalnia;
    Rezerwacja m_rezerwacja;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_wynik = nullptr;
};
