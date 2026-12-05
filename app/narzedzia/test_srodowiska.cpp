// Test środowiska: sprawdza, czy Qt i jego moduły działają, czy widać czytnik NFC
// i czy działa połączenie z serwerem. Uruchom jako pierwszy na nowym komputerze.

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSerialPortInfo>
#include <QSslSocket>
#include <QTextStream>
#include <QUrl>

#include "polaczenie_czytnika.h"

// Wartość "klucz=..." z pliku tekstowego (pusty tekst, gdy brak)
QString wartosc(const QString& nazwaPliku, const QString& klucz)
{
    QFile plik(nazwaPliku);
    if (plik.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream wejscie(&plik);
        while (!wejscie.atEnd()) {
            QString linia = wejscie.readLine().trimmed();
            if (linia.startsWith(klucz + "=")) return linia.mid(klucz.size() + 1).trimmed();
        }
    }
    return "";
}

int main(int argc, char* argv[])
{
    QCoreApplication aplikacja(argc, argv);
    QTextStream wyjscie(stdout);
    int bledy = 0;

    auto wiersz = [&](const QString& nazwa, bool ok, const QString& opis) {
        if (!ok) bledy++;
        wyjscie << (ok ? "  OK     " : "  BŁĄD   ") << nazwa.leftJustified(16) << opis << "\n";
        wyjscie.flush();
    };

    wyjscie << "\nTest środowiska – wypożyczalnia\n\n";

    // Qt
    wiersz("Qt", true, QString("wersja %1").arg(qVersion()));

    // Porty szeregowe i czytnik NFC
    const QList<QSerialPortInfo> porty = PolaczenieCzytnika::dostepnePorty();
    wiersz("Qt SerialPort", true, QString("portów: %1").arg(porty.size()));
    for (const QSerialPortInfo& p : porty) {
        wyjscie << "                         " << p.portName();
        if (p.hasVendorIdentifier()) {
            wyjscie << QString("  (USB %1:%2)")
                           .arg(p.vendorIdentifier(), 4, 16, QChar('0'))
                           .arg(p.productIdentifier(), 4, 16, QChar('0'))
                           .toUpper();
        }
        if (PolaczenieCzytnika::toCzytnik(p)) wyjscie << "  <- czytnik NFC";
        wyjscie << "\n";
    }
    QString ustawienie = wartosc("config.txt", "port_czytnika");
    QString czytnik = PolaczenieCzytnika::znajdzPort(ustawienie.isEmpty() ? "auto" : ustawienie);
    wiersz("Czytnik NFC", !czytnik.isEmpty(), czytnik.isEmpty() ? "nie znaleziono – podłącz czytnik" : czytnik);

    // HTTPS
    bool ssl = QSslSocket::supportsSsl();
    wiersz("HTTPS", ssl, ssl ? "obsługiwane (" + QSslSocket::activeBackend() + ")" : "brak obsługi SSL");

    // Serwer Supabase
    QString adres = wartosc("config.txt", "serwer_url");
    QString plikKlucza = wartosc("config.txt", "plik_klucza");
    QString klucz = wartosc(plikKlucza.isEmpty() ? "secrets.txt" : plikKlucza, "supabase_klucz");
    if (adres.isEmpty() || adres.contains("TWOJ-PROJEKT") || klucz.isEmpty()) {
        wiersz("Serwer", false, "brak adresu w config.txt albo klucza w secrets.txt");
    } else {
        QNetworkAccessManager siec;
        QNetworkRequest zapytanie(QUrl(adres + "/rest/v1/oddzialy?select=id"));
        zapytanie.setRawHeader("apikey", klucz.toUtf8());
        zapytanie.setTransferTimeout(10000);
        QNetworkReply* odpowiedz = siec.get(zapytanie);
        QEventLoop petla;
        QObject::connect(odpowiedz, &QNetworkReply::finished, &petla, &QEventLoop::quit);
        petla.exec();

        int kod = odpowiedz->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (odpowiedz->error() == QNetworkReply::NoError && kod == 200) {
            QJsonArray oddzialy = QJsonDocument::fromJson(odpowiedz->readAll()).array();
            wiersz("Serwer", true, QString("połączono, oddziałów w bazie: %1").arg(oddzialy.size()));
        } else {
            wiersz("Serwer", false, QString("HTTP %1 – %2").arg(kod).arg(odpowiedz->errorString()));
        }
        odpowiedz->deleteLater();
    }

    wyjscie << "\n" << (bledy == 0 ? "Wszystko działa." : QString("Problemów: %1").arg(bledy)) << "\n\n";
    return bledy == 0 ? 0 : 1;
}
