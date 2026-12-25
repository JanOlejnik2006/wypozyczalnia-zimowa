#include "blokada.h"

#include <algorithm>
#include <iterator>

namespace {

constexpr qint64 MINUTA = 60, GODZINA = 60 * MINUTA, TYDZIEN = 7 * 24 * GODZINA;
constexpr qint64 PRZERWY[] = {MINUTA, 5 * MINUTA, 10 * MINUTA, 30 * MINUTA, GODZINA, 2 * GODZINA, TYDZIEN};

}  // namespace

qint64 Blokada::proba(const QString& email)
{
    if (const qint64 czekac = ileCzekac(email); czekac > 0) return czekac;
    Konto& konto = m_konta[email];
    konto.ostatnia = teraz();
    ++konto.proby;
    if (konto.proby >= PROB_BEZ_PRZERWY) {
        konto.przerwaDo = konto.ostatnia.addSecs(PRZERWY[std::min<int>(konto.proby - PROB_BEZ_PRZERWY, std::size(PRZERWY) - 1)]);
    }
    return 0;
}

qint64 Blokada::ileCzekac(const QString& email) const
{
    const auto konto = m_konta.constFind(email);
    if (konto == m_konta.constEnd() || !konto->przerwaDo.isValid()) return 0;
    const qint64 ms = teraz().msecsTo(konto->przerwaDo);
    return ms > 0 ? (ms + 999) / 1000 : 0;
}

void Blokada::oddaj(const QString& email)
{
    const auto konto = m_konta.find(email);
    if (konto == m_konta.end()) return;
    konto->proby = std::max(0, konto->proby - 1);
    konto->przerwaDo = {};
}

void Blokada::zdejmij(const QString& email)
{
    m_konta.remove(email);
}

// Tydzień bez żadnej próby i po przerwie: liczenie od nowa
void Blokada::zapomnijStare()
{
    const QDateTime odKiedy = teraz().addSecs(-TYDZIEN);
    m_konta.removeIf([&](const auto& konto) { return konto->ostatnia <= odKiedy && ileCzekac(konto.key()) == 0; });
}

QString Blokada::opisCzasu(qint64 sekundy)
{
    const auto odmiana = [](qint64 ile, const char* jedna, const char* kilka, const char* wiele) {
        if (ile == 1) return QString(jedna);
        const bool dwieTrzyCztery = ile % 10 >= 2 && ile % 10 <= 4 && (ile % 100 < 12 || ile % 100 > 14);
        return QString("%1 %2").arg(ile).arg(dwieTrzyCztery ? kilka : wiele);
    };
    const auto wGore = [sekundy](qint64 ile) { return (sekundy + ile - 1) / ile; };
    if (sekundy <= 59 * MINUTA) return odmiana(wGore(MINUTA), "minutę", "minuty", "minut");
    if (sekundy <= 23 * GODZINA) return odmiana(wGore(GODZINA), "godzinę", "godziny", "godzin");
    const qint64 dni = wGore(24 * GODZINA);
    return dni == 7 ? QString("tydzień") : odmiana(dni, "dzień", "dni", "dni");
}
