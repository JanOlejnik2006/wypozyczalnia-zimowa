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
    // np. "pn-pt 8:00-18:00", "24.12 8:00-14:00" albo "28.03.2027 zamkniete"
    static const QRegularExpression wzor("^(?:([a-z]{2})(?:-([a-z]{2}))?|(\\d{1,2})\\.(\\d{1,2})(?:\\.(\\d{4}))?) "
                                         "(?:zamkniete|(\\d{1,2}:\\d{2})-(\\d{1,2}:\\d{2}))$");

    std::array<Godziny, 7> tydzien;
    QMap<QString, Godziny> swieta;
    const QStringList czesci = tekst.split(',', Qt::SkipEmptyParts);
    for (const QString& czesc : czesci) {
        const auto pola = wzor.match(czesc.simplified().toLower().replace("ś", "s").replace("ę", "e"));
        const bool zamkniete = pola.captured(6).isEmpty();
        const Godziny godziny{QTime::fromString(pola.captured(6), "H:mm"), QTime::fromString(pola.captured(7), "H:mm")};
        if (!pola.hasMatch() || (!zamkniete && (!godziny.otwarte() || godziny.zamkniecie <= godziny.otwarcie))) {
            return false;   // zły zapis albo zamknięcie przed otwarciem
        }
        if (pola.captured(1).isEmpty()) {
            const bool coRok = pola.captured(5).isEmpty();   // sprawdzane w roku przestępnym, więc 29.02 też jest dniem
            const QDate dzien(coRok ? 2028 : pola.captured(5).toInt(), pola.captured(4).toInt(), pola.captured(3).toInt());
            if (!dzien.isValid()) return false;
            swieta.insert(dzien.toString(coRok ? "MM-dd" : "yyyy-MM-dd"), godziny);
            continue;
        }
        const qsizetype pierwszy = DNI.indexOf(pola.captured(1));
        const qsizetype ostatni = pola.captured(2).isEmpty() ? pierwszy : DNI.indexOf(pola.captured(2));
        if (pierwszy < 0 || ostatni < pierwszy) return false;   // nieznany dzień
        std::fill(tydzien.begin() + pierwszy, tydzien.begin() + ostatni + 1, godziny);
    }
    m_tydzien = tydzien;
    m_swieta = swieta;
    m_zapisGodzin = tekst.simplified();
    return true;
}

QString Oddzial::zapisGodzin() const
{
    return m_zapisGodzin;
}

bool Oddzial::maGodziny() const
{
    return std::any_of(m_tydzien.begin(), m_tydzien.end(), [](const Godziny& g) { return g.otwarte(); });
}

Oddzial::Godziny Oddzial::godziny(int dzien) const
{
    return m_tydzien.at(dzien - 1);
}

Oddzial::Godziny Oddzial::godziny(const QDate& dzien) const
{
    for (const char* wzor : {"yyyy-MM-dd", "MM-dd"}) {
        const auto swieto = m_swieta.constFind(dzien.toString(wzor));
        if (swieto != m_swieta.cend()) return *swieto;
    }
    return godziny(dzien.dayOfWeek());
}

const QMap<QString, Oddzial::Godziny>& Oddzial::swieta() const
{
    return m_swieta;
}
