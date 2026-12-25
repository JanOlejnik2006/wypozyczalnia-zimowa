// Ustawienie własnego PIN-u: przy pierwszym logowaniu nowej osoby, zamiast łatwego PIN-u kierownika
// i na życzenie (Plik → Zmień swój PIN). PIN zna tylko pracownik – kierownik go nie wpisuje.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

#include "model/pracownik.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class Zaplecze;

// „Pokaż PIN” – podgląd nowego PIN-u w obu polach naraz
QCheckBox* podgladPinu(QLineEdit* pin, QLineEdit* powtorz);

class OknoPinu : public QDialog {
    Q_OBJECT

public:
    // dotychczasowy – PIN wpisany przed chwilą przy logowaniu; pusty, a konto ma PIN – okno o niego zapyta
    OknoPinu(Zaplecze& zaplecze, const Pracownik& pracownik, const QString& dotychczasowy, QWidget* rodzic = nullptr);

private:
    void zapisz();

    Zaplecze& m_zaplecze;
    Pracownik m_pracownik;
    QLineEdit* m_dotychczasowy = nullptr;
    QLineEdit* m_pin = nullptr;
    QLineEdit* m_powtorz = nullptr;
    QLabel* m_blad = nullptr;
};
