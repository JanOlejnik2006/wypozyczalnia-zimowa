#include "model/pracownik.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>

namespace {

const QStringList LATWE_PINY = {"0000", "1111", "2222", "3333", "4444", "5555", "6666", "7777", "8888", "9999", "1234", "4321", "0123", "12345", "123456"};

}  // namespace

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

bool Pracownik::maPin() const
{
    return !m_skrotPin.isEmpty();
}

bool Pracownik::maLatwyPin() const
{
    return std::any_of(LATWE_PINY.begin(), LATWE_PINY.end(), [this](const QString& pin) { return pinPoprawny(pin); });
}

bool Pracownik::loginPoprawny(const QString& login)
{
    static const QRegularExpression wzor("\\A[a-z0-9._-]{2,20}\\z");
    return wzor.match(login).hasMatch();
}

QString Pracownik::problemPinu(const QString& pin)
{
    static const QRegularExpression wzor("\\A[0-9]{4,12}\\z");
    if (!wzor.match(pin).hasMatch()) return "PIN: od 4 do 12 cyfr.";
    if (LATWE_PINY.contains(pin)) return "Ten PIN jest zbyt łatwy do odgadnięcia.";
    return {};
}

QString Pracownik::skrot(const QString& login, const QString& pin)
{
    return QString::fromLatin1(
        QCryptographicHash::hash((login + ":" + pin).toUtf8(), QCryptographicHash::Sha256).toHex());
}
