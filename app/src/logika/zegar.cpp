#include "logika/zegar.h"

Zegar::Zegar(QObject* rodzic) : QObject(rodzic) {}

QDate Zegar::dzis() const
{
    return QDate::currentDate().addDays(m_przesuniecie);
}

QDateTime Zegar::teraz() const
{
    const QTime godzina = QTime::currentTime();
    return QDateTime(dzis(), QTime(godzina.hour(), godzina.minute()));
}

int Zegar::przesuniecie() const
{
    return m_przesuniecie;
}

bool Zegar::symulacja() const
{
    return m_przesuniecie != 0;
}

void Zegar::przesun(int dni)
{
    if (dni == 0) {
        return;
    }
    m_przesuniecie += dni;
    emit zmieniono();
}

void Zegar::resetuj()
{
    if (m_przesuniecie == 0) {
        return;
    }
    m_przesuniecie = 0;
    emit zmieniono();
}
