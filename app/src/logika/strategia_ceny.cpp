#include "logika/strategia_ceny.h"

#include "model/cennik.h"
#include "model/sprzet.h"

#include <algorithm>

namespace {

// Czy choć jeden typ sprzętu ma w cenniku podaną stawkę
bool majaStawke(const Cennik& cennik, double Cennik::Stawka::*stawka)
{
    const QStringList typy = cennik.typy();
    return std::any_of(typy.begin(), typy.end(),
                       [&](const QString& typ) { return cennik.stawka(typ).*stawka > 0; });
}

}  // namespace

// ---------------------------------------------------------------------------
// StrategiaCeny – część wspólna (kwoty wprost z cennika)
// ---------------------------------------------------------------------------

StrategiaCeny::StrategiaCeny(const Cennik& cennik)
    : m_cennik(cennik)
{
}

bool StrategiaCeny::godzinowa() const
{
    return false;
}

bool StrategiaCeny::dostepna() const
{
    return true;
}

double StrategiaCeny::doplataZaGodziny(const Sprzet&, int) const
{
    return 0.0;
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

QString CenaDzienna::klucz() const
{
    return "dzienna";
}

QString CenaDzienna::nazwa() const
{
    return "Stawka dzienna";
}

double CenaDzienna::cena(const Sprzet& sprzet, const Okres& okres) const
{
    return m_cennik.stawka(sprzet.typ()).cenaDzien * std::max(1, okres.ile);
}

double CenaDzienna::karaZaSpoznienie(const Sprzet& sprzet, int dniSpoznienia) const
{
    return m_cennik.stawka(sprzet.typ()).karaDzien * std::max(0, dniSpoznienia);
}

// ---------------------------------------------------------------------------
// CenaGodzinowa – stawka godzinowa × liczba godzin, najwyżej stawka dzienna
// ---------------------------------------------------------------------------

QString CenaGodzinowa::klucz() const
{
    return "godzinowa";
}

QString CenaGodzinowa::nazwa() const
{
    return "Stawka godzinowa";
}

bool CenaGodzinowa::godzinowa() const
{
    return true;
}

bool CenaGodzinowa::dostepna() const
{
    return majaStawke(m_cennik, &Cennik::Stawka::cenaGodzina);
}

double CenaGodzinowa::cena(const Sprzet& sprzet, const Okres& okres) const
{
    const Cennik::Stawka stawka = m_cennik.stawka(sprzet.typ());
    if (stawka.cenaGodzina <= 0) {
        return stawka.cenaDzien;
    }
    return std::min(stawka.cenaGodzina * std::max(1, okres.ile), stawka.cenaDzien);
}

double CenaGodzinowa::doplataZaGodziny(const Sprzet& sprzet, int godziny) const
{
    const Cennik::Stawka stawka = m_cennik.stawka(sprzet.typ());
    return std::min(stawka.cenaGodzina * std::max(0, godziny), stawka.karaDzien);
}

// ---------------------------------------------------------------------------
// CenaWeekendowa – soboty i niedziele taniej
// ---------------------------------------------------------------------------

QString CenaWeekendowa::klucz() const
{
    return "weekendowa";
}

QString CenaWeekendowa::nazwa() const
{
    return "Stawka weekendowa";
}

bool CenaWeekendowa::dostepna() const
{
    return majaStawke(m_cennik, &Cennik::Stawka::cenaWeekend);
}

double CenaWeekendowa::cena(const Sprzet& sprzet, const Okres& okres) const
{
    const Cennik::Stawka stawka = m_cennik.stawka(sprzet.typ());
    double suma = 0.0;
    for (int i = 0; i < std::max(1, okres.ile); ++i) {
        const bool weekend = okres.od.addDays(i).dayOfWeek() >= Qt::Saturday;
        suma += weekend && stawka.cenaWeekend > 0 ? stawka.cenaWeekend : stawka.cenaDzien;
    }
    return suma;
}

// ---------------------------------------------------------------------------
// CenaTygodniowa – pełne tygodnie taniej, reszta po stawce dziennej
// ---------------------------------------------------------------------------

QString CenaTygodniowa::klucz() const
{
    return "tygodniowa";
}

QString CenaTygodniowa::nazwa() const
{
    return "Stawka tygodniowa";
}

bool CenaTygodniowa::dostepna() const
{
    return majaStawke(m_cennik, &Cennik::Stawka::cenaTydzien);
}

double CenaTygodniowa::cena(const Sprzet& sprzet, const Okres& okres) const
{
    const Cennik::Stawka stawka = m_cennik.stawka(sprzet.typ());
    if (stawka.cenaTydzien <= 0) {
        return CenaDzienna::cena(sprzet, okres);
    }
    const int dni = std::max(1, okres.ile);
    return (dni / 7) * stawka.cenaTydzien + std::min((dni % 7) * stawka.cenaDzien, stawka.cenaTydzien);
}
