#include "logika/strategia_ceny.h"

#include "model/cennik.h"
#include "model/sprzet.h"

#include <algorithm>

// ---------------------------------------------------------------------------
// StrategiaCeny – część wspólna (kwoty wprost z cennika)
// ---------------------------------------------------------------------------

StrategiaCeny::StrategiaCeny(const Cennik& cennik)
    : m_cennik(cennik)
{
}

double StrategiaCeny::kaucja(const Sprzet& sprzet) const
{
    return m_cennik.stawka(sprzet.typ()).kaucja;
}

double StrategiaCeny::karaZaUszkodzenie(const Sprzet& sprzet) const
{
    return m_cennik.stawka(sprzet.typ()).karaUszkodzenie;
}

double StrategiaCeny::karaZaZgubienie(const Sprzet& sprzet) const
{
    return m_cennik.stawka(sprzet.typ()).karaZgubienie;
}

// ---------------------------------------------------------------------------
// CenaDzienna – stawka dzienna × liczba dni
// ---------------------------------------------------------------------------

QString CenaDzienna::nazwa() const
{
    return "Stawka dzienna";
}

double CenaDzienna::cena(const Sprzet& sprzet, int dni) const
{
    return m_cennik.stawka(sprzet.typ()).cenaDzien * std::max(1, dni);
}

double CenaDzienna::karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const
{
    return m_cennik.stawka(sprzet.typ()).karaDzien * std::max(0, dniSpoznienia);
}
