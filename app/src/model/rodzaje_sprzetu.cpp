#include "model/rodzaje_sprzetu.h"

#include <QMap>
#include <QStringList>

namespace {

// "dlugosc=170,din=8" → {dlugosc: "170", din: "8"}; false = zły format
bool rozbijCechy(const QString& tekst, QMap<QString, QString>& cechy)
{
    cechy.clear();
    const QStringList czesci = tekst.split(',', Qt::SkipEmptyParts);
    for (const QString& czesc : czesci) {
        const qsizetype rowna = czesc.indexOf('=');
        if (rowna <= 0) {
            return false;
        }
        cechy.insert(czesc.left(rowna).trimmed().toLower(), czesc.mid(rowna + 1).trimmed());
    }
    return true;
}

// Liczba całkowita z zakresu [min, max]
bool liczbaCalkowita(const QString& tekst, int min, int max, int& wynik)
{
    bool ok = false;
    const int wartosc = tekst.toInt(&ok);
    if (!ok || wartosc < min || wartosc > max) {
        return false;
    }
    wynik = wartosc;
    return true;
}

// Długość w cm – wspólne dla nart, snowboardu i kijków
bool odczytajDlugosc(const QString& tekst, int min, int max, int& dlugosc)
{
    QMap<QString, QString> cechy;
    return rozbijCechy(tekst, cechy) && cechy.contains("dlugosc")
        && liczbaCalkowita(cechy.value("dlugosc"), min, max, dlugosc);
}

}  // namespace

// ---------------------------------------------------------------------------
// Fabryka – jedyne miejsce, które zna wszystkie rodzaje sprzętu
// ---------------------------------------------------------------------------

std::unique_ptr<Sprzet> Sprzet::utworz(const QString& typ, const QString& uid, const QString& nazwa)
{
    const QString t = typ.trimmed().toLower();
    if (t == "narty")     return std::make_unique<Narty>(uid, nazwa);
    if (t == "snowboard") return std::make_unique<Snowboard>(uid, nazwa);
    if (t == "buty")      return std::make_unique<Buty>(uid, nazwa);
    if (t == "kask")      return std::make_unique<Kask>(uid, nazwa);
    if (t == "kijki")     return std::make_unique<Kijki>(uid, nazwa);
    return nullptr;
}

// ---------------------------------------------------------------------------
// Narty – długość i ustawienie wiązań (DIN)
// ---------------------------------------------------------------------------

QString Narty::typ() const
{
    return "narty";
}

QString Narty::cechyTekst() const
{
    return QString("dlugosc=%1,din=%2").arg(m_dlugosc).arg(m_din);
}

bool Narty::ustawCechy(const QString& tekst)
{
    QMap<QString, QString> cechy;
    int dlugosc = 0;
    if (!rozbijCechy(tekst, cechy) || !cechy.contains("dlugosc") || !cechy.contains("din")
        || !liczbaCalkowita(cechy.value("dlugosc"), 50, 250, dlugosc)) {
        return false;
    }
    bool ok = false;
    const double din = cechy.value("din").toDouble(&ok);
    if (!ok || din < 0.5 || din > 20) {
        return false;
    }
    m_dlugosc = dlugosc;
    m_din = din;
    return true;
}

QString Narty::opisCech() const
{
    return QString("%1 cm, DIN %2").arg(m_dlugosc).arg(m_din);
}

int Narty::dlugosc() const
{
    return m_dlugosc;
}

double Narty::din() const
{
    return m_din;
}

void Narty::ustawDlugosc(int cm)
{
    m_dlugosc = cm;
}

void Narty::ustawDin(double din)
{
    m_din = din;
}

// ---------------------------------------------------------------------------
// Snowboard – długość
// ---------------------------------------------------------------------------

QString Snowboard::typ() const
{
    return "snowboard";
}

QString Snowboard::cechyTekst() const
{
    return QString("dlugosc=%1").arg(m_dlugosc);
}

bool Snowboard::ustawCechy(const QString& tekst)
{
    return odczytajDlugosc(tekst, 80, 200, m_dlugosc);
}

QString Snowboard::opisCech() const
{
    return QString("%1 cm").arg(m_dlugosc);
}

int Snowboard::dlugosc() const
{
    return m_dlugosc;
}

void Snowboard::ustawDlugosc(int cm)
{
    m_dlugosc = cm;
}

// ---------------------------------------------------------------------------
// Buty – rozmiar EU
// ---------------------------------------------------------------------------

QString Buty::typ() const
{
    return "buty";
}

QString Buty::cechyTekst() const
{
    return QString("rozmiar=%1").arg(m_rozmiar);
}

bool Buty::ustawCechy(const QString& tekst)
{
    QMap<QString, QString> cechy;
    return rozbijCechy(tekst, cechy) && cechy.contains("rozmiar")
        && liczbaCalkowita(cechy.value("rozmiar"), 20, 52, m_rozmiar);
}

QString Buty::opisCech() const
{
    return QString("rozmiar %1").arg(m_rozmiar);
}

int Buty::rozmiar() const
{
    return m_rozmiar;
}

void Buty::ustawRozmiar(int rozmiar)
{
    m_rozmiar = rozmiar;
}

// ---------------------------------------------------------------------------
// Kask – rozmiar literowy
// ---------------------------------------------------------------------------

QString Kask::typ() const
{
    return "kask";
}

QString Kask::cechyTekst() const
{
    return "rozmiar=" + m_rozmiar;
}

bool Kask::ustawCechy(const QString& tekst)
{
    static const QStringList ROZMIARY = {"XS", "S", "M", "L", "XL", "XXL"};
    QMap<QString, QString> cechy;
    if (!rozbijCechy(tekst, cechy)) {
        return false;
    }
    const QString rozmiar = cechy.value("rozmiar").toUpper();
    if (!ROZMIARY.contains(rozmiar)) {
        return false;
    }
    m_rozmiar = rozmiar;
    return true;
}

QString Kask::opisCech() const
{
    return "rozmiar " + m_rozmiar;
}

QString Kask::rozmiar() const
{
    return m_rozmiar;
}

void Kask::ustawRozmiar(const QString& rozmiar)
{
    m_rozmiar = rozmiar.toUpper();
}

// ---------------------------------------------------------------------------
// Kijki – długość
// ---------------------------------------------------------------------------

QString Kijki::typ() const
{
    return "kijki";
}

QString Kijki::cechyTekst() const
{
    return QString("dlugosc=%1").arg(m_dlugosc);
}

bool Kijki::ustawCechy(const QString& tekst)
{
    return odczytajDlugosc(tekst, 60, 160, m_dlugosc);
}

QString Kijki::opisCech() const
{
    return QString("%1 cm").arg(m_dlugosc);
}

int Kijki::dlugosc() const
{
    return m_dlugosc;
}

void Kijki::ustawDlugosc(int cm)
{
    m_dlugosc = cm;
}
