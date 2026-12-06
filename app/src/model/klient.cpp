#include "model/klient.h"

#include <algorithm>

namespace {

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
