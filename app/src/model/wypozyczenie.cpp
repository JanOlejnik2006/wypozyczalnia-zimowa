#include "model/wypozyczenie.h"

#include <algorithm>

QString statusNaTekst(StatusWypozyczenia status)
{
    return status == StatusWypozyczenia::Otwarte ? "otwarte" : "zamkniete";
}

bool statusZTekstu(const QString& tekst, StatusWypozyczenia& status)
{
    const QString t = tekst.trimmed().toLower();
    if (t == "otwarte") {
        status = StatusWypozyczenia::Otwarte;
        return true;
    }
    if (t == "zamkniete") {
        status = StatusWypozyczenia::Zamkniete;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Wypozyczenie::Pozycja – klasa wewnętrzna
// ---------------------------------------------------------------------------

Wypozyczenie::Pozycja::Pozycja(const QString& uid, double cena)
    : m_uid(uid)
    , m_cena(cena)
{
}

QString Wypozyczenie::Pozycja::uid() const
{
    return m_uid;
}

double Wypozyczenie::Pozycja::cena() const
{
    return m_cena;
}

bool Wypozyczenie::Pozycja::zwrocona() const
{
    return m_dataZwrotu.isValid();
}

QDate Wypozyczenie::Pozycja::dataZwrotu() const
{
    return m_dataZwrotu;
}

double Wypozyczenie::Pozycja::kara() const
{
    return m_kara;
}

void Wypozyczenie::Pozycja::ustawCene(double cena)
{
    m_cena = cena;
}

void Wypozyczenie::Pozycja::zwroc(const QDate& data, double kara)
{
    m_dataZwrotu = data;
    m_kara = kara;
}

// ---------------------------------------------------------------------------
// Wypozyczenie
// ---------------------------------------------------------------------------

Wypozyczenie::Wypozyczenie(const QString& id, const QString& idKlienta, const QString& oddzial,
                           const QDate& dataOd, const QDate& dataDo, double kaucja)
    : m_id(id)
    , m_idKlienta(idKlienta)
    , m_oddzial(oddzial)
    , m_dataOd(dataOd)
    , m_dataDo(dataDo)
    , m_kaucja(kaucja)
{
}

QString Wypozyczenie::id() const
{
    return m_id;
}

QString Wypozyczenie::idKlienta() const
{
    return m_idKlienta;
}

QString Wypozyczenie::oddzial() const
{
    return m_oddzial;
}

QDate Wypozyczenie::dataOd() const
{
    return m_dataOd;
}

QDate Wypozyczenie::dataDo() const
{
    return m_dataDo;
}

int Wypozyczenie::liczbaDni() const
{
    return std::max<int>(1, static_cast<int>(m_dataOd.daysTo(m_dataDo)));
}

double Wypozyczenie::kaucja() const
{
    return m_kaucja;
}

StatusWypozyczenia Wypozyczenie::status() const
{
    return m_status;
}

bool Wypozyczenie::otwarte() const
{
    return m_status == StatusWypozyczenia::Otwarte;
}

std::vector<Wypozyczenie::Pozycja>& Wypozyczenie::pozycje()
{
    return m_pozycje;
}

const std::vector<Wypozyczenie::Pozycja>& Wypozyczenie::pozycje() const
{
    return m_pozycje;
}

void Wypozyczenie::dodajPozycje(const Pozycja& pozycja)
{
    m_pozycje.push_back(pozycja);
}

Wypozyczenie::Pozycja* Wypozyczenie::pozycja(const QString& uid)
{
    for (Pozycja& p : m_pozycje) {
        if (p.uid() == uid) {
            return &p;
        }
    }
    return nullptr;
}

const Wypozyczenie::Pozycja* Wypozyczenie::pozycja(const QString& uid) const
{
    for (const Pozycja& p : m_pozycje) {
        if (p.uid() == uid) {
            return &p;
        }
    }
    return nullptr;
}

bool Wypozyczenie::wszystkoZwrocone() const
{
    return liczbaNiezwroconych() == 0;
}

int Wypozyczenie::liczbaNiezwroconych() const
{
    return static_cast<int>(std::count_if(m_pozycje.begin(), m_pozycje.end(),
                                          [](const Pozycja& p) { return !p.zwrocona(); }));
}

bool Wypozyczenie::przeterminowane(const QDate& dzis) const
{
    return otwarte() && dzis > m_dataDo && liczbaNiezwroconych() > 0;
}

int Wypozyczenie::dniSpoznienia(const QDate& dzis) const
{
    return std::max<int>(0, static_cast<int>(m_dataDo.daysTo(dzis)));
}

double Wypozyczenie::sumaCen() const
{
    double suma = 0.0;
    for (const Pozycja& p : m_pozycje) {
        suma += p.cena();
    }
    return suma;
}

double Wypozyczenie::sumaKar() const
{
    double suma = 0.0;
    for (const Pozycja& p : m_pozycje) {
        suma += p.kara();
    }
    return suma;
}

void Wypozyczenie::przedluz(const QDate& noweDataDo)
{
    m_dataDo = noweDataDo;
}

void Wypozyczenie::ustawKaucje(double kaucja)
{
    m_kaucja = kaucja;
}

void Wypozyczenie::zamknij()
{
    m_status = StatusWypozyczenia::Zamkniete;
}
