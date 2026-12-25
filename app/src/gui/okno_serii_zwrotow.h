// Seria zwrotów: po zamknięciu stoku wraca naraz sprzęt wielu klientów. Skanuje się wszystko po kolei,
// a program sam rozdziela sztuki na wypożyczenia i na końcu pokazuje, komu ile oddać.
// Tylko sprzęt cały – uszkodzony przyjmuje się na ekranie Zwrot.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE i POLIMORFIZM – okienko jest też OdbiorcaSkanu.

#pragma once

#include <QDialog>
#include <QStringList>

#include "gui/odbiorca_skanu.h"

class PasekPlatnosci;
class QLabel;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class OknoSeriiZwrotow : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    explicit OknoSeriiZwrotow(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    bool przyjmijSkan(const QString& uid) override;
    int przyjete() const;   // ile sztuk przyjęto

private:
    void odswiez();
    void przyjmij();

    Wypozyczalnia& m_wypozyczalnia;
    QStringList m_uidy;
    int m_przyjete = 0;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_podsumowanie = nullptr;
    PasekPlatnosci* m_platnosc = nullptr;
    QPushButton* m_usun = nullptr;
    QPushButton* m_przyjmij = nullptr;
};
