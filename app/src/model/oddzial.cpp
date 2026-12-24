#include "model/oddzial.h"

#include <QRegularExpression>
#include <QStringList>
#include <algorithm>

Oddzial::Oddzial(const QString& id, const QString& telefon)
    : m_id(id)
    , m_telefon(telefon)
{
}

QString Oddzial::id() const
{
    return m_id;
}

QString Oddzial::telefon() const
{
    return m_telefon;
}

void Oddzial::ustawPolozenie(double szerokosc, double dlugosc)
{
    m_maPolozenie = true;
    m_szerokosc = szerokosc;
    m_dlugosc = dlugosc;
}

bool Oddzial::maPolozenie() const
{
    return m_maPolozenie;
}

double Oddzial::szerokosc() const
{
    return m_szerokosc;
}

double Oddzial::dlugosc() const
{
    return m_dlugosc;
}

bool Oddzial::ustawGodziny(const QString& tekst)
{
    static const QStringList DNI{"pn", "wt", "sr", "cz", "pt", "sb", "nd"};
    // np. "pn-pt 8:00-18:00" albo "sb 9:00-14:00"
    static const QRegularExpression wzor("^([a-z]{2})(?:-([a-z]{2}))? (\\d{1,2}:\\d{2})-(\\d{1,2}:\\d{2})$");

    std::array<Godziny, 7> tydzien;
    const QStringList czesci = tekst.split(',', Qt::SkipEmptyParts);
    for (const QString& czesc : czesci) {
        const auto pola = wzor.match(czesc.simplified().toLower().replace("ś", "s"));
        const qsizetype pierwszy = DNI.indexOf(pola.captured(1));
        const qsizetype ostatni = pola.captured(2).isEmpty() ? pierwszy : DNI.indexOf(pola.captured(2));
        const Godziny godziny{QTime::fromString(pola.captured(3), "H:mm"), QTime::fromString(pola.captured(4), "H:mm")};
        if (pierwszy < 0 || ostatni < pierwszy || !godziny.otwarte() || godziny.zamkniecie <= godziny.otwarcie) {
            return false;   // zły zapis, nieznany dzień albo zamknięcie przed otwarciem
        }
        std::fill(tydzien.begin() + pierwszy, tydzien.begin() + ostatni + 1, godziny);
    }
    m_tydzien = tydzien;
    return true;
}

bool Oddzial::maGodziny() const
{
    return std::any_of(m_tydzien.begin(), m_tydzien.end(), [](const Godziny& g) { return g.otwarte(); });
}

Oddzial::Godziny Oddzial::godziny(int dzien) const
{
    return m_tydzien.at(dzien - 1);
}
