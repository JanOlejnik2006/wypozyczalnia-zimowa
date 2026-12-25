#include "podpis.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QUrl>
#include <QtEndian>

#ifdef Z_OPENSSL
#include <memory>
#include <openssl/evp.h>
#include <openssl/x509.h>
#endif

namespace {

// Początek danych urządzenia: skrót domeny (32 bajty), znaczniki (1), licznik (4)
constexpr qsizetype NAGLOWEK = 37;
constexpr qsizetype POCZATEK_ID = NAGLOWEK + 16 + 2;   // dalej model urządzenia (16), długość numeru (2) i numer
constexpr quint8 OBECNY = 0x01, SPRAWDZONY = 0x04, Z_KLUCZEM = 0x40;   // SPRAWDZONY = odcisk palca, twarz albo PIN

QByteArray sha256(const QByteArray& dane)
{
    return QCryptographicHash::hash(dane, QCryptographicHash::Sha256);
}

#ifdef Z_OPENSSL
using Klucz = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

// Tylko klucze, o które prosi strona: krzywa P-256 (ES256) albo RSA od 2048 bitów (RS256, starszy Windows Hello)
Klucz wczytaj(const QByteArray& der)
{
    const auto* poczatek = reinterpret_cast<const unsigned char*>(der.constData());
    const unsigned char* koniec = poczatek;
    Klucz klucz(d2i_PUBKEY(nullptr, &koniec, long(der.size())), &EVP_PKEY_free);
    if (!klucz || koniec != poczatek + der.size()) return {nullptr, &EVP_PKEY_free};
    char krzywa[32] = {};
    const bool p256 = EVP_PKEY_is_a(klucz.get(), "EC") && EVP_PKEY_get_group_name(klucz.get(), krzywa, sizeof krzywa, nullptr) == 1
                      && qstrcmp(krzywa, "prime256v1") == 0;
    const bool rsa = EVP_PKEY_is_a(klucz.get(), "RSA") && EVP_PKEY_get_bits(klucz.get()) >= 2048;
    if (!p256 && !rsa) klucz.reset();
    return klucz;
}
#endif

}  // namespace

Podpis::Podpis(const QString& adresStrony) : m_adresStrony(adresStrony), m_domena(QUrl(adresStrony).host()) {}

bool Podpis::dostepny()
{
#ifdef Z_OPENSSL
    return true;
#else
    return false;
#endif
}

QByteArray Podpis::wyzwanie(const QByteArray& daneKlienta)
{
    return QJsonDocument::fromJson(daneKlienta)["challenge"].toString().toLatin1();
}

bool Podpis::zgodne(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const char* rodzaj,
                    const QByteArray& oczekiwane, Dane& dane) const
{
    const QJsonObject klient = QJsonDocument::fromJson(daneKlienta).object();
    if (klient["type"].toString() != QLatin1String(rodzaj) || klient["origin"].toString() != m_adresStrony
        || klient["crossOrigin"].toBool() || oczekiwane.isEmpty() || wyzwanie(daneKlienta) != oczekiwane) {
        return false;
    }
    if (daneUrzadzenia.size() < NAGLOWEK || daneUrzadzenia.left(32) != sha256(m_domena.toUtf8())) return false;
    const quint8 znaczniki = quint8(daneUrzadzenia[32]);
    dane.licznik = qFromBigEndian<quint32>(daneUrzadzenia.constData() + 33);
    return (znaczniki & OBECNY) && (znaczniki & SPRAWDZONY);
}

bool Podpis::nowy(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const QByteArray& klucz,
                  const QByteArray& wyzwanie, Dane& dane) const
{
    if (!zgodne(daneKlienta, daneUrzadzenia, "webauthn.create", wyzwanie, dane)) return false;
    if (daneUrzadzenia.size() < POCZATEK_ID || !(quint8(daneUrzadzenia[32]) & Z_KLUCZEM)) return false;
    const qsizetype dlugosc = qFromBigEndian<quint16>(daneUrzadzenia.constData() + POCZATEK_ID - 2);
    if (dlugosc < 16 || dlugosc > 1023 || daneUrzadzenia.size() < POCZATEK_ID + dlugosc) return false;
    dane.id = daneUrzadzenia.mid(POCZATEK_ID, dlugosc);
#ifdef Z_OPENSSL
    return wczytaj(klucz) != nullptr;
#else
    Q_UNUSED(klucz)
    return false;
#endif
}

bool Podpis::logowanie(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const QByteArray& klucz,
                       const QByteArray& podpis, const QByteArray& wyzwanie, Dane& dane) const
{
    if (!zgodne(daneKlienta, daneUrzadzenia, "webauthn.get", wyzwanie, dane)) return false;
#ifdef Z_OPENSSL
    const Klucz publiczny = wczytaj(klucz);
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> obliczenie(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    if (!publiczny || !obliczenie) return false;
    const QByteArray podpisane = daneUrzadzenia + sha256(daneKlienta);
    const auto bajty = [](const QByteArray& b) { return reinterpret_cast<const unsigned char*>(b.constData()); };
    return EVP_DigestVerifyInit(obliczenie.get(), nullptr, EVP_sha256(), nullptr, publiczny.get()) == 1
           && EVP_DigestVerify(obliczenie.get(), bajty(podpis), size_t(podpis.size()), bajty(podpisane), size_t(podpisane.size())) == 1;
#else
    Q_UNUSED(klucz)
    Q_UNUSED(podpis)
    return false;
#endif
}
