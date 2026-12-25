#include "model/pracownik.h"

#include <QCryptographicHash>

Pracownik::Pracownik(const QString& login, const QString& imie, const QString& nazwisko, const QString& skrotPin,
                     bool kierownik)
    : m_login(login)
    , m_imie(imie)
    , m_nazwisko(nazwisko)
    , m_skrotPin(skrotPin.toLower())
    , m_kierownik(kierownik)
{
}

QString Pracownik::login() const
{
    return m_login;
}

QString Pracownik::imie() const
{
    return m_imie;
}

QString Pracownik::nazwisko() const
{
    return m_nazwisko;
}

QString Pracownik::skrotPin() const
{
    return m_skrotPin;
}

bool Pracownik::kierownik() const
{
    return m_kierownik;
}

QString Pracownik::pelneNazwisko() const
{
    return (m_imie + " " + m_nazwisko).trimmed();
}

bool Pracownik::pinPoprawny(const QString& pin) const
{
    return !pin.isEmpty() && skrot(m_login, pin) == m_skrotPin;
}

QString Pracownik::skrot(const QString& login, const QString& pin)
{
    return QString::fromLatin1(
        QCryptographicHash::hash((login + ":" + pin).toUtf8(), QCryptographicHash::Sha256).toHex());
}
