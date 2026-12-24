#include "model/sprzet.h"

#include <array>

namespace {

// Wszystkie stany – do zamiany tekstu z pliku na stan
constexpr std::array<StanSprzetu, 6> WSZYSTKIE_STANY = {
    StanSprzetu::Dostepny,  StanSprzetu::Wypozyczony, StanSprzetu::WTransporcie,
    StanSprzetu::WSerwisie, StanSprzetu::Uszkodzony,  StanSprzetu::Zgubiony,
};

const char* STARA_NAKLEJKA = " (stara naklejka)";   // w nazwie, więc widzą to też inne oddziały

}  // namespace

QString stanNaTekst(StanSprzetu stan)
{
    switch (stan) {
    case StanSprzetu::Dostepny:     return "dostepny";
    case StanSprzetu::Wypozyczony:  return "wypozyczony";
    case StanSprzetu::WTransporcie: return "w_transporcie";
    case StanSprzetu::WSerwisie:    return "w_serwisie";
    case StanSprzetu::Uszkodzony:   return "uszkodzony";
    case StanSprzetu::Zgubiony:     return "zgubiony";
    }
    return {};
}

bool stanZTekstu(const QString& tekst, StanSprzetu& stan)
{
    const QString szukany = tekst.trimmed().toLower();
    for (StanSprzetu s : WSZYSTKIE_STANY) {
        if (stanNaTekst(s) == szukany) {
            stan = s;
            return true;
        }
    }
    return false;
}

QString stanDoWyswietlenia(StanSprzetu stan)
{
    switch (stan) {
    case StanSprzetu::Dostepny:     return "dostępny";
    case StanSprzetu::Wypozyczony:  return "wypożyczony";
    case StanSprzetu::WTransporcie: return "w transporcie";
    case StanSprzetu::WSerwisie:    return "w serwisie";
    case StanSprzetu::Uszkodzony:   return "uszkodzony";
    case StanSprzetu::Zgubiony:     return "zgubiony";
    }
    return {};
}

Sprzet::Sprzet(const QString& uid, const QString& nazwa)
    : m_uid(uid)
    , m_nazwa(nazwa)
{
}

QString Sprzet::uid() const
{
    return m_uid;
}

QString Sprzet::nazwa() const
{
    return m_nazwa;
}

StanSprzetu Sprzet::stan() const
{
    return m_stan;
}

QString Sprzet::oddzial() const
{
    return m_oddzial;
}

QString Sprzet::lokalizacja() const
{
    return m_lokalizacja;
}

void Sprzet::ustawNazwe(const QString& nazwa)
{
    m_nazwa = nazwa;
}

void Sprzet::ustawStan(StanSprzetu stan)
{
    m_stan = stan;
}

void Sprzet::ustawOddzial(const QString& oddzial)
{
    m_oddzial = oddzial;
}

void Sprzet::ustawLokalizacje(const QString& lokalizacja)
{
    m_lokalizacja = lokalizacja;
}

bool Sprzet::dostepny() const
{
    return m_stan == StanSprzetu::Dostepny;
}

void Sprzet::oznaczStaraNaklejke()
{
    m_nazwa += STARA_NAKLEJKA;
    m_stan = StanSprzetu::Zgubiony;
}

bool Sprzet::staraNaklejka() const
{
    return m_stan == StanSprzetu::Zgubiony && m_nazwa.endsWith(STARA_NAKLEJKA);
}

// Sprzet::utworz() jest w rodzaje_sprzetu.cpp – musi znać wszystkie klasy pochodne
