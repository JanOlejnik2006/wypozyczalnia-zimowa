// Lista pracowników: dodanie osoby, zmiana danych i roli, wyczyszczenie PIN-u, usunięcie. Dla kierownika; role nadaje administrator.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <optional>

#include "model/pracownik.h"

class QTableWidget;
class Zaplecze;

class OknoPracownikow : public QDialog {
    Q_OBJECT

public:
    explicit OknoPracownikow(Zaplecze& zaplecze, QWidget* rodzic = nullptr);

private:
    void pokaz();
    std::optional<Pracownik> formularz(const Pracownik* zmieniany);   // puste = anulowano
    void dodaj();
    void zmien();
    void usun();
    bool zapisz(const std::vector<Pracownik>& nowi);

    Zaplecze& m_zaplecze;
    QTableWidget* m_tabela = nullptr;
};
