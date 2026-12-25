#include "konfiguracja.h"

#include <QFile>
#include <QTextStream>
#include <QUrl>

bool Konfiguracja::wczytaj(const QString& plik, QString* blad)
{
    m_wartosci.clear();

    QFile wejscie(plik);
    if (!wejscie.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (blad) *blad = "nie można otworzyć " + plik + " – skopiuj config.example.txt jako config.txt";
        return false;
    }

    QTextStream strumien(&wejscie);
    while (!strumien.atEnd()) {
        const QString linia = strumien.readLine().trimmed();
        if (linia.isEmpty() || linia.startsWith('#')) {
            continue;
        }
        const qsizetype rownosc = linia.indexOf('=');
        if (rownosc <= 0) {
            continue;
        }
        m_wartosci.insert(linia.left(rownosc).trimmed(), linia.mid(rownosc + 1).trimmed());
    }
    return true;
}

QString Konfiguracja::wartosc(const QString& klucz, const QString& domyslna) const
{
    return m_wartosci.value(klucz, domyslna);
}

QString Konfiguracja::oddzial() const
{
    return wartosc("oddzial");
}

QString Konfiguracja::portCzytnika() const
{
    const QString port = wartosc("port_czytnika", "auto");
    return port.isEmpty() ? "auto" : port;
}

QString Konfiguracja::serwerUrl() const
{
    const QString adres = wartosc("serwer_url");
    return adres.contains("TWOJ-PROJEKT") ? QString() : adres;
}

bool Konfiguracja::serwerSzyfrowany() const
{
    const QUrl adres(serwerUrl());
    return adres.scheme() == "https" || adres.host() == "127.0.0.1" || adres.host() == "localhost";
}

QString Konfiguracja::plikKlucza() const
{
    const QString plik = wartosc("plik_klucza", "secrets.txt");
    return plik.isEmpty() ? "secrets.txt" : plik;
}
