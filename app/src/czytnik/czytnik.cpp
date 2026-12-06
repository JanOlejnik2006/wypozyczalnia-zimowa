#include "czytnik/czytnik.h"

Czytnik::Czytnik(QObject* rodzic) : QObject(rodzic) {}

Czytnik::Stan Czytnik::stan() const
{
    return m_stan;
}

QString Czytnik::opisStanu() const
{
    return m_opisStanu;
}

bool Czytnik::gotowy() const
{
    return m_stan == Stan::Gotowy;
}

void Czytnik::ustawStan(Stan stan, const QString& opis)
{
    if (stan == m_stan && opis == m_opisStanu) {
        return;
    }
    m_stan = stan;
    m_opisStanu = opis;
    emit stanZmieniony(stan, opis);
}

QString Czytnik::normalizujUid(const QString& tekst)
{
    QString uid;
    for (QChar znak : tekst) {
        if (!znak.isSpace() && znak != ':' && znak != '-') {
            uid += znak.toUpper();
        }
    }
    return uid;
}

bool Czytnik::poprawnyUid(const QString& uid)
{
    if (uid.size() < 8 || uid.size() > 20 || uid.size() % 2 != 0) {
        return false;
    }
    for (QChar znak : uid) {
        bool cyfra = znak >= '0' && znak <= '9';
        bool litera = znak >= 'A' && znak <= 'F';
        if (!cyfra && !litera) {
            return false;
        }
    }
    return true;
}
