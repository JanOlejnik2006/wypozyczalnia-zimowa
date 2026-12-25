// Symulacja ruchu: co kilka sekund coś się dzieje w wypożyczalni – ktoś wypożycza, ktoś oddaje.
//
// Wymagania prowadzącego:
//   - POLIMORFIZM – trzyma zdarzenia jako std::unique_ptr<ZdarzenieRuchu> i nie wie, które wylosowała.
//
// Ile sprzętu jest u klientów, pilnują wagi zdarzeń: gdy magazyn jest pełny, częściej ktoś wypożycza,
// a gdy pustoszeje, częściej ktoś oddaje. Przy przyspieszeniu razem z ruchem szybciej idzie zegar programu:
// rano i po południu jest tłok, a noc i dni, w których oddział jest zamknięty, są pomijane. Przy otwartym okienku symulacja czeka, bo człowiek właśnie coś zatwierdza.

#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <vector>

#include "symulacja/zdarzenia_ruchu.h"

class Zegar;

class SymulacjaRuchu : public QObject {
    Q_OBJECT

public:
    // pracownicy – loginy załogi, która obsługuje ten ruch (w historii widać różne osoby)
    SymulacjaRuchu(Wypozyczalnia& wypozyczalnia, std::shared_ptr<DanePokazu> dane, const QStringList& pracownicy,
                   Zegar& zegar, QObject* rodzic = nullptr);
    ~SymulacjaRuchu() override;   // oddaje zwykły zegar

    void uruchom();
    void wstrzymaj();
    bool dziala() const;

    // Średni czas między zdarzeniami; prawdziwe odstępy są raz krótsze, raz dłuższe
    void ustawOdstep(int milisekundy);
    int odstep() const;

    // Prawdziwe tempo wypożyczalni, tylko tyle razy szybciej; 1 = zwykły zegar i ustawOdstep()
    void ustawPrzyspieszenie(int razy);
    int przyspieszenie() const;

    bool krok();   // jedno zdarzenie od razu; false = akurat nie było na czym

signals:
    void zdarzenie(const ZdarzenieRuchu::Wpis& wpis);

private:
    static constexpr int MINUT_MIEDZY = 5;   // średnio co tyle ktoś podchodzi do lady (przy magazynie pokazu)

    void nastepne();
    void pominZamkniete();
    int sredniOdstep() const;   // ms prawdziwego czasu

    Wypozyczalnia& m_wypozyczalnia;
    std::shared_ptr<DanePokazu> m_dane;
    QStringList m_pracownicy;
    std::vector<std::unique_ptr<ZdarzenieRuchu>> m_zdarzenia;
    QTimer m_timer;
    Zegar& m_zegar;
    int m_odstep = 3000;
    int m_razy = 1;
};
