#include "logika/zegar.h"

Zegar::Zegar(QObject* rodzic) : QObject(rodzic)
{
    m_takt.setInterval(1000);
    connect(&m_takt, &QTimer::timeout, this, [this] {
        emit tyknelo();
        if (dzis() == m_dzien) return;
        m_dzien = dzis();
        emit zmieniono();
    });
}

QDateTime Zegar::symulowane() const
{
    return m_od.addMSecs(m_start.msecsTo(QDateTime::currentDateTime()) * m_tempo);
}

QDate Zegar::dzis() const
{
    return m_start.isValid() ? symulowane().date() : QDate::currentDate().addDays(m_przesuniecie);
}

QDateTime Zegar::teraz() const
{
    const QDateTime chwila = m_start.isValid() ? symulowane() : QDateTime(dzis(), QTime::currentTime());
    const QTime godzina = chwila.time();
    return QDateTime(chwila.date(), QTime(godzina.hour(), godzina.minute()));
}

int Zegar::przesuniecie() const
{
    return m_start.isValid() ? int(QDate::currentDate().daysTo(dzis())) : m_przesuniecie;
}

bool Zegar::symulacja() const
{
    return m_start.isValid() || m_przesuniecie != 0;
}

void Zegar::przesun(int dni)
{
    if (dni == 0) {
        return;
    }
    if (m_start.isValid()) {
        m_od = m_od.addDays(dni);
        m_dzien = dzis();
    } else {
        m_przesuniecie += dni;
    }
    emit zmieniono();
}

void Zegar::resetuj()
{
    if (!symulacja()) {
        return;
    }
    m_przesuniecie = 0;
    m_start = {};
    m_tempo = 1;
    m_takt.stop();
    emit zmieniono();
}

void Zegar::ustawTempo(int razy)
{
    m_od = m_start.isValid() ? symulowane() : QDateTime(dzis(), QTime::currentTime());
    m_start = QDateTime::currentDateTime();
    m_tempo = razy;
    m_dzien = dzis();
    m_takt.start();
    emit tyknelo();
}

int Zegar::tempo() const
{
    return m_tempo;
}

void Zegar::skoczDo(const QDateTime& chwila)
{
    if (!m_start.isValid()) {
        return;
    }
    m_od = chwila;
    m_start = QDateTime::currentDateTime();
    const bool inny = dzis() != m_dzien;
    m_dzien = dzis();
    emit tyknelo();
    if (inny) emit zmieniono();
}

void Zegar::koniecTempa()
{
    if (!m_start.isValid()) {
        return;
    }
    m_start = {};
    m_tempo = 1;
    m_takt.stop();
    emit zmieniono();
}
