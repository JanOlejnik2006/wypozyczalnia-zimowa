// Symulacja ruchu: co kilka sekund coś się dzieje w wypożyczalni – ktoś wypożycza, ktoś oddaje.
//
// Wymagania prowadzącego:
//   - POLIMORFIZM – trzyma zdarzenia jako std::unique_ptr<ZdarzenieRuchu> i nie wie, które wylosowała.
//
// Ile sprzętu jest u klientów, pilnują wagi zdarzeń: gdy magazyn jest pełny, częściej ktoś wypożycza,
// a gdy pustoszeje, częściej ktoś oddaje. Przy otwartym okienku symulacja czeka, bo człowiek właśnie coś zatwierdza.

#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <vector>

#include "symulacja/zdarzenia_ruchu.h"

class SymulacjaRuchu : public QObject {
    Q_OBJECT

public:
    // pracownicy – loginy załogi, która obsługuje ten ruch (w historii widać różne osoby)
    SymulacjaRuchu(Wypozyczalnia& wypozyczalnia, std::shared_ptr<DanePokazu> dane, const QStringList& pracownicy,
                   QObject* rodzic = nullptr);

    void uruchom();
    void wstrzymaj();
    bool dziala() const;

    // Średni czas między zdarzeniami; prawdziwe odstępy są raz krótsze, raz dłuższe
    void ustawOdstep(int milisekundy);
    int odstep() const;

    bool krok();   // jedno zdarzenie od razu; false = akurat nie było na czym

signals:
    void zdarzenie(const ZdarzenieRuchu::Wpis& wpis);

private:
    void nastepne();

    Wypozyczalnia& m_wypozyczalnia;
    std::shared_ptr<DanePokazu> m_dane;
    QStringList m_pracownicy;
    std::vector<std::unique_ptr<ZdarzenieRuchu>> m_zdarzenia;
    QTimer m_timer;
    int m_odstep = 3000;
};
