#include "model/cennik.h"

void Cennik::ustaw(const QString& typ, const Stawka& stawka)
{
    m_stawki.insert(typ, stawka);
}

bool Cennik::zawiera(const QString& typ) const
{
    return m_stawki.contains(typ);
}

Cennik::Stawka Cennik::stawka(const QString& typ) const
{
    return m_stawki.value(typ, Stawka{});
}

QStringList Cennik::typy() const
{
    return m_stawki.keys();
}

bool Cennik::pusty() const
{
    return m_stawki.isEmpty();
}

void Cennik::dodajKomplet(const Komplet& komplet)
{
    m_komplety.push_back(komplet);
}

const std::vector<Cennik::Komplet>& Cennik::komplety() const
{
    return m_komplety;
}

void Cennik::ustawOplaty(const Oplaty& oplaty)
{
    m_oplaty = oplaty;
}

const Cennik::Oplaty& Cennik::oplaty() const
{
    return m_oplaty;
}
