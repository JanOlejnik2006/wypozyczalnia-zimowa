#include "gui/blokada.h"

#include <QCoreApplication>
#include <QEvent>
#include <QTimer>

Blokada::Blokada(const std::function<qint64()>& czas, QObject* rodzic) : QObject(rodzic), m_czas(czas)
{
    m_odRuchu.start();
    QCoreApplication::instance()->installEventFilter(this);
    auto* zegar = new QTimer(this);
    connect(zegar, &QTimer::timeout, this, &Blokada::sprawdz);
    zegar->start(5000);
}

void Blokada::ruch()
{
    m_odRuchu.restart();
}

void Blokada::sprawdz()
{
    const qint64 czas = m_czas();
    if (czas <= 0 || m_odRuchu.elapsed() < czas) return;
    ruch();
    emit bezczynnosc();
}

bool Blokada::eventFilter(QObject* obiekt, QEvent* zdarzenie)
{
    switch (zdarzenie->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
    case QEvent::KeyPress:
        ruch();
        break;
    default:
        break;
    }
    return QObject::eventFilter(obiekt, zdarzenie);
}
