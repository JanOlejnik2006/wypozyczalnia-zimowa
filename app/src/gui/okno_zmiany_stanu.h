// Zmiana stanu wielu sztuk: wybiera się stan, skanuje rzeczy po kolei i zatwierdza całą listę naraz.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE I POLIMORFIZM – OdbiorcaSkanu.

#pragma once

#include <QDialog>
#include <QStringList>

#include "gui/odbiorca_skanu.h"
#include "model/sprzet.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class OknoZmianyStanu : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    OknoZmianyStanu(Wypozyczalnia& wypozyczalnia, const std::vector<StanSprzetu>& stany, QWidget* rodzic = nullptr);

    bool przyjmijSkan(const QString& uid) override;
    int zmienione() const;

private:
    void pokaz();
    void zmien();

    Wypozyczalnia& m_wypozyczalnia;
    QStringList m_uidy;
    int m_zmienione = 0;
    QComboBox* m_stan = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_wynik = nullptr;
    QPushButton* m_zmien = nullptr;
};
