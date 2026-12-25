#include "model/wypozyczenie.h"

#include <algorithm>

namespace {

const QString COFNIETE = "cofnięte";

}  // namespace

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

void Wypozyczenie::Pozycja::zwroc(const QDate& data, double kara, const QString& pracownik,
                                  const QString& uwagi)
{
    m_dataZwrotu = data;
    m_uwagi = uwagi;
    m_kara = kara;
    m_pracownikZwrotu = pracownik;
}

QString Wypozyczenie::Pozycja::uwagi() const
{
    return m_uwagi;
}

bool Wypozyczenie::Pozycja::wymieniona() const
{
    return zwrocona() && m_cena == 0.0 && m_uwagi.startsWith("wymiana");
}

QString Wypozyczenie::Pozycja::pracownikZwrotu() const
{
    return m_pracownikZwrotu;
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

QDate Wypozyczenie::koniec() const
{
    QDate wynik = m_dataDo;
    for (const Pozycja& p : m_pozycje) {
        wynik = std::max(wynik, p.dataZwrotu());   // nieważna data (niezwrócona) jest najmniejsza
    }
    return wynik;
}

int Wypozyczenie::liczbaDni() const
{
    return std::max<int>(1, static_cast<int>(m_dataOd.daysTo(m_dataDo)));
}

QString Wypozyczenie::pracownik() const
{
    return m_pracownik;
}

QString Wypozyczenie::taryfa() const
{
    return m_taryfa;
}

int Wypozyczenie::godziny() const
{
    return m_godziny;
}

QTime Wypozyczenie::godzinaOd() const
{
    return m_godzinaOd;
}

int Wypozyczenie::okres() const
{
    return m_godziny > 0 ? m_godziny : liczbaDni();
}

QDateTime Wypozyczenie::poczatek() const
{
    return m_godziny > 0 ? QDateTime(m_dataOd, m_godzinaOd) : m_dataOd.startOfDay();
}

QDateTime Wypozyczenie::termin() const
{
    return m_godziny > 0 ? poczatek().addSecs(m_godziny * 3600) : m_dataDo.startOfDay();
}

QString Wypozyczenie::opisOkresu() const
{
    if (m_godziny > 0) return QString("%1 godz.").arg(m_godziny);
    return liczbaDni() == 1 ? QString("1 dzień") : QString("%1 dni").arg(liczbaDni());
}

QString Wypozyczenie::opisTerminu() const
{
    return termin().toString(m_godziny > 0 ? "dd.MM.yyyy HH:mm" : "dd.MM.yyyy");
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

bool Wypozyczenie::przeterminowane(const QDateTime& teraz) const
{
    return przeterminowane(teraz.date()) || (otwarte() && liczbaNiezwroconych() > 0 && godzinySpoznienia(teraz) > 0);
}

QString Wypozyczenie::opisSpoznienia(const QDateTime& teraz) const
{
    const int dni = dniSpoznienia(teraz.date());
    if (dni == 0) return QString("%1 godz.").arg(godzinySpoznienia(teraz));
    return dni == 1 ? QString("1 dzień") : QString("%1 dni").arg(dni);
}

int Wypozyczenie::dniSpoznienia(const QDate& dzis) const
{
    return std::max<int>(0, static_cast<int>(m_dataDo.daysTo(dzis)));
}

int Wypozyczenie::godzinySpoznienia(const QDateTime& teraz) const
{
    constexpr qint64 TOLERANCJA_S = 15 * 60;
    if (m_godziny == 0 || teraz.date() != m_dataDo) {
        return 0;
    }
    const qint64 poTerminie = termin().secsTo(teraz);
    return poTerminie <= TOLERANCJA_S ? 0 : static_cast<int>((poTerminie + 3599) / 3600);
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

QString Wypozyczenie::uwagi() const
{
    return m_uwagi;
}

bool Wypozyczenie::cofniete() const
{
    return m_uwagi == COFNIETE;
}

void Wypozyczenie::ustawUwagi(const QString& uwagi)
{
    m_uwagi = uwagi;
}

void Wypozyczenie::oznaczCofniete(const QDate& dzien)
{
    for (Pozycja& p : m_pozycje) {
        p.ustawCene(0.0);
        p.zwroc(dzien, 0.0, m_pracownik, COFNIETE);
    }
    m_kaucja = 0.0;
    m_uwagi = COFNIETE;
    zamknij();
}

void Wypozyczenie::ustawKlienta(const QString& idKlienta)
{
    m_idKlienta = idKlienta;
}

void Wypozyczenie::ustawPracownika(const QString& login)
{
    m_pracownik = login;
}

void Wypozyczenie::ustawTaryfe(const QString& taryfa)
{
    m_taryfa = taryfa;
}

void Wypozyczenie::ustawGodziny(const QTime& godzinaOd, int godziny)
{
    m_godzinaOd = godzinaOd;
    m_godziny = godziny;
    m_dataDo = termin().date();
}

void Wypozyczenie::ustawKaucje(double kaucja)
{
    m_kaucja = kaucja;
}

void Wypozyczenie::zamknij()
{
    m_status = StatusWypozyczenia::Zamkniete;
}
