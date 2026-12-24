#include "symulacja/symulacja_ruchu.h"

#include <QApplication>
#include <algorithm>

#include "logika/wypozyczalnia.h"
#include "symulacja/dane_pokazu.h"

SymulacjaRuchu::SymulacjaRuchu(Wypozyczalnia& wypozyczalnia, std::shared_ptr<DanePokazu> dane,
                               const QStringList& pracownicy, QObject* rodzic)
    : QObject(rodzic), m_wypozyczalnia(wypozyczalnia), m_dane(std::move(dane)), m_pracownicy(pracownicy)
{
    m_zdarzenia.push_back(std::make_unique<NoweWypozyczenie>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<ZwrotSprzetu>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<PrzedluzenieWypozyczenia>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<NaprawaSprzetu>(m_wypozyczalnia, *m_dane));

    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &SymulacjaRuchu::nastepne);
}

void SymulacjaRuchu::uruchom()
{
    m_timer.start(std::min(m_odstep, 1000));   // pierwsze zdarzenie zaraz po włączeniu
}

void SymulacjaRuchu::wstrzymaj()
{
    m_timer.stop();
}

bool SymulacjaRuchu::dziala() const
{
    return m_timer.isActive();
}

void SymulacjaRuchu::ustawOdstep(int milisekundy)
{
    m_odstep = milisekundy;
    if (dziala()) uruchom();
}

int SymulacjaRuchu::odstep() const
{
    return m_odstep;
}

void SymulacjaRuchu::nastepne()
{
    m_timer.start(m_odstep / 2 + m_dane->los().bounded(m_odstep));
    if (!QApplication::activeModalWidget() && !QApplication::activePopupWidget()) {
        krok();
    }
}

bool SymulacjaRuchu::krok()
{
    const double zajete = m_dane->zajete(m_wypozyczalnia);
    int suma = 0;
    for (const std::unique_ptr<ZdarzenieRuchu>& zdarzenie : m_zdarzenia) {
        suma += zdarzenie->waga(zajete);
    }
    int los = m_dane->los().bounded(suma);
    size_t ktore = 0;
    while (los >= m_zdarzenia[ktore]->waga(zajete)) {
        los -= m_zdarzenia[ktore++]->waga(zajete);
    }

    const QString zalogowany = m_wypozyczalnia.pracownik();
    if (!m_pracownicy.isEmpty()) {
        m_wypozyczalnia.ustawPracownika(m_pracownicy[m_dane->los().bounded(int(m_pracownicy.size()))]);
    }
    ZdarzenieRuchu::Wpis wpis;
    const bool udalo = m_zdarzenia[ktore]->wykonaj(wpis);
    m_wypozyczalnia.ustawPracownika(zalogowany);

    if (udalo) {
        wpis.czas = QTime::currentTime();
        emit zdarzenie(wpis);
    }
    return udalo;
}
