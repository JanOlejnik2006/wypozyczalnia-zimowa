// Okno zwrotu sprzętu wypożyczonego w innym oddziale: sztuki z wypożyczenia do zaznaczenia,
// uszkodzenia, kary i dopłata na żywo. Skan przy otwartym oknie zaznacza kolejną sztukę.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <QStringList>
#include <vector>

#include "gui/odbiorca_skanu.h"

class ObceWypozyczenie;
class QLabel;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class OknoZwrotuObcego : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    struct Wybor {
        QString uid;
        bool uszkodzony = false;
    };

    // zeskanowany – UID zaznaczony na start
    OknoZwrotuObcego(const Wypozyczalnia& wypozyczalnia, const ObceWypozyczenie& obce, const QString& zeskanowany,
                     QWidget* rodzic = nullptr);

    std::vector<Wybor> wybrane() const;   // sztuki zaznaczone do zwrotu
    bool przyjmijSkan(const QString& uid) override;

private:
    void przelicz();

    const Wypozyczalnia& m_wypozyczalnia;
    const ObceWypozyczenie& m_obce;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_suma = nullptr;
    QPushButton* m_przyjmij = nullptr;
};
