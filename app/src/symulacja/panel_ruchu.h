// Panel „Ruch na żywo” z boku okna: ile sprzętu jest u klientów, ile wolnego i co się właśnie dzieje.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.
//
// Liczby odświeżają się co sekundę prosto z Wypozyczalni, więc widać w nich też to, co człowiek zrobi ręcznie.

#pragma once

#include <QMap>
#include <QStringList>
#include <QWidget>

#include "symulacja/zdarzenia_ruchu.h"

class QLabel;
class QProgressBar;
class QPushButton;
class QTextEdit;
class SymulacjaRuchu;
class Wypozyczalnia;

class PanelRuchu : public QWidget {
    Q_OBJECT

public:
    PanelRuchu(const Wypozyczalnia& wypozyczalnia, SymulacjaRuchu& symulacja, QWidget* rodzic = nullptr);

private:
    void odswiez();
    void dopisz(const ZdarzenieRuchu::Wpis& wpis);

    static constexpr int MAKS_WPISOW = 60;

    const Wypozyczalnia& m_wypozyczalnia;
    QLabel* m_wypozyczone = nullptr;
    QLabel* m_wolne = nullptr;
    QLabel* m_poTerminie = nullptr;
    QMap<QString, QProgressBar*> m_zajete;   // typ sprzętu → jaka część jest u klientów
    QLabel* m_dzis = nullptr;
    QTextEdit* m_lista = nullptr;
    QStringList m_wpisy;                     // HTML, najnowszy pierwszy
};
