#include "model/klient.h"

#include <algorithm>

#include <QStringList>

namespace {

const char* USUNIETO = "usunięto";   // zamiast nazwiska, tak samo na serwerze (funkcja porzadki() w db/schema.sql)

// Same cyfry, np. "+48 600-100-200" → "48600100200"
QString tylkoCyfry(const QString& tekst)
{
    QString cyfry;
    for (QChar znak : tekst) {
        if (znak.isDigit()) {
            cyfry += znak;
        }
    }
    return cyfry;
}

}  // namespace

Klient::Klient(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon)
    : m_id(id)
    , m_imie(imie)
    , m_nazwisko(nazwisko)
    , m_telefon(telefon)
{
}

QString Klient::id() const
{
    return m_id;
}

QString Klient::imie() const
{
    return m_imie;
}

QString Klient::nazwisko() const
{
    return m_nazwisko;
}

QString Klient::telefon() const
{
    return m_telefon;
}

QString Klient::pelneNazwisko() const
{
    return (m_imie + ' ' + m_nazwisko).trimmed();
}

QString Klient::konto() const
{
    return m_konto;
}

const Klient::Dodatki& Klient::dodatki() const
{
    return m_dodatki;
}

bool Klient::grupa() const
{
    return !m_dodatki.opiekun.isEmpty();
}

QString Klient::opisMiar() const
{
    QStringList miary;
    if (m_dodatki.wzrost > 0) miary << QString("%1 cm").arg(m_dodatki.wzrost);
    if (!m_dodatki.but.isEmpty()) miary << "but " + m_dodatki.but;
    if (!m_dodatki.din.isEmpty()) miary << "DIN " + m_dodatki.din;
    return miary.join(", ");
}

void Klient::ustawDodatki(const Dodatki& dodatki)
{
    m_dodatki = dodatki;
}

void Klient::ustawImie(const QString& imie)
{
    m_imie = imie;
}

void Klient::ustawNazwisko(const QString& nazwisko)
{
    m_nazwisko = nazwisko;
}

void Klient::ustawTelefon(const QString& telefon)
{
    m_telefon = telefon;
}

void Klient::ustawKonto(const QString& konto)
{
    m_konto = konto;
}

void Klient::usunDane()
{
    m_imie.clear();
    m_nazwisko = USUNIETO;
    m_telefon.clear();
    m_konto.clear();
    m_dodatki = {};
}

bool Klient::usuniety() const
{
    return m_imie.isEmpty() && m_nazwisko == USUNIETO;
}

bool Klient::taSamaOsoba(const Klient& inny) const
{
    const QString numer = tylkoCyfry(m_telefon).right(9);
    return numer.size() == 9 && numer == tylkoCyfry(inny.m_telefon).right(9)
        && m_nazwisko.compare(inny.m_nazwisko, Qt::CaseInsensitive) == 0;
}

bool Klient::pasuje(const QString& fraza) const
{
    const QString f = fraza.trimmed();
    if (f.isEmpty()) {
        return true;   // pusta fraza – pokaż wszystkich
    }

    // Telefon: fraza z samych cyfr (spacje, myślniki i "+" dozwolone) – fragment numeru
    const bool numer = std::all_of(f.begin(), f.end(), [](QChar z) {
        return z.isDigit() || z == ' ' || z == '-' || z == '+';
    });
    if (numer) {
        return tylkoCyfry(m_telefon).contains(tylkoCyfry(f));
    }

    // Nazwisko (albo "imię nazwisko") – początek, bez rozróżniania wielkości liter
    return m_nazwisko.startsWith(f, Qt::CaseInsensitive)
        || pelneNazwisko().startsWith(f, Qt::CaseInsensitive);
}
