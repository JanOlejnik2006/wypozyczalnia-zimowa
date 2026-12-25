#include "dane/szyfr.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QStringList>
#include <QtEndian>

namespace {

const QString PRZEDROSTEK = "enc1:";
constexpr int BAJTY_NUMERU = 16;
constexpr int BAJTY_PODPISU = 16;
const QString ZNAKI_KODU = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   // bez I, L, O, U – łatwo je pomylić przy przepisywaniu
constexpr int BITY_SUMY = 12;
constexpr int DLUGOSC_KODU = (Szyfr::BAJTY_KLUCZA * 8 + BITY_SUMY) / 5;

QByteArray hmac(const QByteArray& klucz, const QByteArray& dane)
{
    return QMessageAuthenticationCode::hash(dane, klucz, QCryptographicHash::Sha256);
}

QByteArray losoweBajty(int ile)
{
    QByteArray bajty(ile, Qt::Uninitialized);
    for (char& bajt : bajty) bajt = char(QRandomGenerator::system()->bounded(256));   // generator systemowy, do kryptografii
    return bajty;
}

}  // namespace

Szyfr::Szyfr(const QByteArray& klucz)
    : m_klucz(klucz)
    , m_doSzyfrowania(hmac(klucz, "szyfrowanie"))
    , m_doPodpisu(hmac(klucz, "podpis"))
{
    Q_ASSERT(klucz.size() == BAJTY_KLUCZA);
}

Szyfr Szyfr::losowy()
{
    return Szyfr(losoweBajty(BAJTY_KLUCZA));
}

// ------------------------------------------------------------------ pola

bool Szyfr::zaszyfrowane(const QString& pole)
{
    return pole.startsWith(PRZEDROSTEK);
}

QByteArray Szyfr::szyfruj(const QByteArray& numer, const QByteArray& dane) const
{
    QByteArray wynik = dane;
    QByteArray blok;
    for (qsizetype i = 0; i < dane.size(); ++i) {
        const qsizetype wBloku = i % 32;
        if (wBloku == 0) {
            QByteArray licznik(4, 0);
            qToBigEndian(quint32(i / 32), licznik.data());
            blok = hmac(m_doSzyfrowania, numer + licznik);
        }
        wynik[i] = char(dane[i] ^ blok[wBloku]);
    }
    return wynik;
}

QByteArray Szyfr::podpis(const QByteArray& numer, const QByteArray& dane) const
{
    return hmac(m_doPodpisu, numer + dane).left(BAJTY_PODPISU);
}

QString Szyfr::zaszyfruj(const QString& tekst) const
{
    if (tekst.isEmpty()) return tekst;
    const QByteArray numer = losoweBajty(BAJTY_NUMERU);
    const QByteArray dane = szyfruj(numer, tekst.toUtf8());
    return PRZEDROSTEK + QString::fromLatin1((numer + dane + podpis(numer, dane)).toBase64());
}

std::optional<QString> Szyfr::odszyfruj(const QString& pole) const
{
    if (!zaszyfrowane(pole)) return pole;
    const auto odczytane = QByteArray::fromBase64Encoding(pole.mid(PRZEDROSTEK.size()).toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    if (!odczytane || odczytane.decoded.size() < BAJTY_NUMERU + BAJTY_PODPISU) return std::nullopt;
    const QByteArray numer = odczytane.decoded.left(BAJTY_NUMERU);
    const QByteArray dane = odczytane.decoded.mid(BAJTY_NUMERU, odczytane.decoded.size() - BAJTY_NUMERU - BAJTY_PODPISU);
    if (podpis(numer, dane) != odczytane.decoded.right(BAJTY_PODPISU)) return std::nullopt;
    return QString::fromUtf8(szyfruj(numer, dane));
}

// ------------------------------------------------------------------ kod zapasowy

QString Szyfr::odcisk() const
{
    return QString::fromLatin1(hmac(m_klucz, "odcisk").left(6).toHex());
}

QString Szyfr::kod() const
{
    const QByteArray bity = m_klucz + QCryptographicHash::hash(m_klucz, QCryptographicHash::Sha256).left(2);
    QStringList grupy;
    for (int i = 0; i < DLUGOSC_KODU; ++i) {
        int znak = 0;
        for (int b = i * 5; b < i * 5 + 5; ++b) znak = znak * 2 + ((quint8(bity[b / 8]) >> (7 - b % 8)) & 1);
        if (i % 4 == 0) grupy << QString();
        grupy.last() += ZNAKI_KODU[znak];
    }
    return grupy.join('-');
}

std::optional<Szyfr> Szyfr::zKodu(const QString& kod)
{
    QByteArray bity(BAJTY_KLUCZA + 2, 0);
    int ile = 0;
    for (QChar znak : kod.toUpper()) {
        if (znak == '-' || znak.isSpace()) continue;
        if (znak == 'O') znak = '0';
        if (znak == 'I' || znak == 'L') znak = '1';
        const qsizetype wartosc = ZNAKI_KODU.indexOf(znak);
        if (wartosc < 0 || ile == DLUGOSC_KODU) return std::nullopt;
        for (int b = 0; b < 5; ++b) {
            const int bit = ile * 5 + b;
            if ((wartosc >> (4 - b)) & 1) bity[bit / 8] = char(quint8(bity[bit / 8]) | (1 << (7 - bit % 8)));
        }
        ++ile;
    }
    const Szyfr szyfr(bity.left(BAJTY_KLUCZA));
    if (ile != DLUGOSC_KODU) return std::nullopt;
    // Suma kontrolna: 12 bitów za kluczem
    const QByteArray suma = QCryptographicHash::hash(szyfr.m_klucz, QCryptographicHash::Sha256).left(2);
    if (suma[0] != bity[BAJTY_KLUCZA] || (quint8(suma[1]) & 0xF0) != quint8(bity[BAJTY_KLUCZA + 1])) return std::nullopt;
    return szyfr;
}
