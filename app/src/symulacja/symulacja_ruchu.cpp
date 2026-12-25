#include "symulacja/symulacja_ruchu.h"

#include <QApplication>
#include <algorithm>

#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"
#include "symulacja/dane_pokazu.h"

SymulacjaRuchu::SymulacjaRuchu(Wypozyczalnia& wypozyczalnia, std::shared_ptr<DanePokazu> dane,
                               const QStringList& pracownicy, Zegar& zegar, QObject* rodzic)
    : QObject(rodzic), m_wypozyczalnia(wypozyczalnia), m_dane(std::move(dane)), m_pracownicy(pracownicy), m_zegar(zegar)
{
    m_zdarzenia.push_back(std::make_unique<NoweWypozyczenie>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<ZwrotSprzetu>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<PrzedluzenieWypozyczenia>(m_wypozyczalnia, *m_dane));
    m_zdarzenia.push_back(std::make_unique<NaprawaSprzetu>(m_wypozyczalnia, *m_dane));

    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &SymulacjaRuchu::nastepne);
}

SymulacjaRuchu::~SymulacjaRuchu()
{
    ustawPrzyspieszenie(1);
}

void SymulacjaRuchu::uruchom()
{
    if (m_razy > 1) m_zegar.ustawTempo(m_razy);
    m_timer.start(std::min(sredniOdstep(), 1000));   // pierwsze zdarzenie zaraz po włączeniu
}

void SymulacjaRuchu::wstrzymaj()
{
    m_timer.stop();
    if (m_razy > 1) m_zegar.ustawTempo(0);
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

void SymulacjaRuchu::ustawPrzyspieszenie(int razy)
{
    if (razy == m_razy) return;
    m_razy = std::max(1, razy);
    if (m_razy == 1) m_zegar.koniecTempa();
    else m_zegar.ustawTempo(dziala() ? m_razy : 0);
    if (dziala()) uruchom();
}

int SymulacjaRuchu::przyspieszenie() const
{
    return m_razy;
}

int SymulacjaRuchu::sredniOdstep() const
{
    if (m_razy == 1) return m_odstep;
    const int godzina = m_zegar.teraz().time().hour();
    const double tlok = godzina < 11 || godzina >= 15 ? 0.7 : 1.5;   // rano przed stokiem i po powrocie z niego
    return std::max(20, int(MINUT_MIEDZY * 60'000 * tlok / m_razy));
}

void SymulacjaRuchu::pominZamkniete()
{
    const Oddzial oddzial = m_wypozyczalnia.zaplecze().oddzial();
    const QDateTime teraz = m_zegar.teraz();
    for (int dni = 0; dni < 14; ++dni) {
        const QDate dzien = teraz.date().addDays(dni);
        const Oddzial::Godziny godziny = oddzial.maGodziny() ? oddzial.godziny(dzien) : Oddzial::Godziny{QTime(8, 0), QTime(18, 0)};
        if (!godziny.otwarte() || (dni == 0 && teraz.time() >= godziny.zamkniecie)) continue;
        if (dni > 0 || teraz.time() < godziny.otwarcie) m_zegar.skoczDo(QDateTime(dzien, godziny.otwarcie));
        return;
    }
}

void SymulacjaRuchu::nastepne()
{
    if (m_razy > 1) pominZamkniete();
    const int odstep = sredniOdstep();
    m_timer.start(odstep / 2 + m_dane->los().bounded(odstep));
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
        wpis.czas = m_razy > 1 ? m_zegar.teraz().time() : QTime::currentTime();
        emit zdarzenie(wpis);
    }
    return udalo;
}
