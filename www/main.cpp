// Strona WWW dla klientów – program serwera: stany magazynowe, cennik, mapa oddziałów, konta i rezerwacje.
// Uruchamiać z folderu app/ (tam leżą config.txt, secrets.txt i dane/): ./build/www/strona_www
//
// Opcje: --port 8080, --siec (dostęp z innych komputerów w sieci; bez tego tylko ten komputer)
//
// Ustawienia (wzory: config.example.txt, secrets.example.txt, dane_przykladowe/firma.txt):
//   dane/firma.txt     nazwa firmy, adres, NIP, kontakt – stopka i dokumenty
//   dane/oddzialy.txt  telefony, godziny otwarcia i miejsca oddziałów na mapie
//   config.txt         adres_strony (publiczny adres https) i skrzynka, z której idą wiadomości

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <memory>

#include "baza.h"
#include "dane/repozytorium_plikowe.h"
#include "konfiguracja.h"
#include "konta.h"
#include "mapa.h"
#include "passkey.h"
#include "poczta.h"
#include "rezerwacje.h"
#include "serwer_www.h"
#include "stany.h"
#include "strony.h"

int main(int argc, char* argv[])
{
    QCoreApplication program(argc, argv);
    QCoreApplication::setApplicationName("wypozyczalnia-www");
    QTextStream wyjscie(stdout);
    QTextStream bledy(stderr);

    QCommandLineParser parser;
    parser.setApplicationDescription("Strona WWW wypożyczalni");
    parser.addHelpOption();
    const QCommandLineOption opcjaPort("port", "Port serwera (domyślnie 8080)", "numer", "8080");
    const QCommandLineOption opcjaSiec("siec", "Dostęp z innych komputerów w sieci lokalnej (konta działają tylko na tym)");
    parser.addOptions({opcjaPort, opcjaSiec});
    parser.process(program);

    bool poprawnyPort = false;
    const quint16 port = parser.value(opcjaPort).toUShort(&poprawnyPort);
    if (!poprawnyPort) {
        bledy << "Niepoprawny port: " << parser.value(opcjaPort) << Qt::endl;
        return 1;
    }

    Konfiguracja konfiguracja;
    konfiguracja.wczytaj();
    Konfiguracja sekrety;
    sekrety.wczytaj(konfiguracja.plikKlucza());
    const QString klucz = sekrety.wartosc("supabase_klucz");
    if (konfiguracja.serwerUrl().isEmpty() || klucz.isEmpty()) {
        bledy << "Brak serwer_url w config.txt albo supabase_klucz w secrets.txt – uruchom program z folderu app/" << Qt::endl;
        return 1;
    }
    QString adresStrony = konfiguracja.wartosc("adres_strony");
    while (adresStrony.endsWith('/')) adresStrony.chop(1);
    const bool publiczna = adresStrony.startsWith("https://");
    // Na publicznym serwerze lepiej nie ruszyć, niż ruszyć źle ustawionym
    if (!adresStrony.isEmpty() && !publiczna) {
        bledy << "adres_strony w config.txt musi zaczynać się od https://" << Qt::endl;
        return 1;
    }
    if (publiczna && !klucz.startsWith("sb_secret_")) {
        bledy << "Publiczna strona potrzebuje w secrets.txt klucza tajnego (sb_secret_…)" << Qt::endl;
        return 1;
    }
    if (publiczna && !konfiguracja.serwerSzyfrowany()) {
        bledy << "serwer_url w config.txt musi zaczynać się od https:// – inaczej klucz i dane klientów szłyby siecią otwarcie" << Qt::endl;
        return 1;
    }
    if (publiczna && parser.isSet(opcjaSiec)) {
        bledy << "Z adres_strony=https://… strona słucha tylko na tym komputerze, a z sieci łączy program od https. Uruchom bez --siec" << Qt::endl;
        return 1;
    }
    if (publiczna && QFile::permissions(konfiguracja.plikKlucza()).testFlag(QFileDevice::ReadOther)) {
        bledy << "Uwaga: secrets.txt może przeczytać każdy użytkownik tego komputera (chmod 640 secrets.txt)" << Qt::endl;
    }
    const QString adresLinkow = adresStrony.isEmpty() ? QString("http://localhost:%1").arg(port) : adresStrony;

    // Te same pliki, z których korzysta aplikacja; brakujące skopiują się z danych przykładowych
    RepozytoriumPlikowe pliki;
    Baza baza(konfiguracja.serwerUrl(), klucz);
    Stany stany(baza, pliki);
    QString blad;
    if (!pliki.przygotuj(&blad, konfiguracja.oddzial()) || !stany.wczytajPliki(&blad)) {
        bledy << "Błąd w danych: " << blad << Qt::endl;
        return 1;
    }
    Konfiguracja firma;
    firma.wczytaj("dane/firma.txt");

    // Polimorfizm: dalej liczy się tylko Poczta& – prawdziwa skrzynka albo plik
    std::unique_ptr<Poczta> poczta;
    const QString serwerPoczty = konfiguracja.wartosc("smtp_serwer");
    if (serwerPoczty.isEmpty()) {
        poczta = std::make_unique<PocztaPlik>("dane/poczta.txt");
    } else {
        poczta = std::make_unique<PocztaSmtp>(serwerPoczty, konfiguracja.wartosc("smtp_port", "465").toUShort(),
                                              konfiguracja.wartosc("smtp_login"), sekrety.wartosc("smtp_haslo"),
                                              konfiguracja.wartosc("smtp_login"), firma.wartosc("nazwa", "Wypożyczalnia zimowa"));
    }

    const QString regulamin = firma.wartosc("obowiazuje_od");
    Konta konta(baza, *poczta, adresLinkow, regulamin.isEmpty() ? "wersja pokazowa" : regulamin);
    Passkey passkey(baza, konta, *poczta, adresLinkow);
    passkey.sprawdzBaze();
    Rezerwacje rezerwacje(baza, stany, konta, *poczta);
    Mapa mapa(adresStrony, QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/mapa");
    Strony strony;

    SerwerWww serwer(adresStrony);
    if (publiczna && !poczta->wysyla()) serwer.wylaczKonta();
    for (Obsluga* czesc : std::initializer_list<Obsluga*>{&stany, &konta, &passkey, &rezerwacje, &mapa, &strony}) {
        serwer.dodaj(*czesc);
    }
    if (!serwer.uruchom(parser.isSet(opcjaSiec) ? QHostAddress(QHostAddress::Any) : QHostAddress(QHostAddress::LocalHost),
                        port, &blad)) {
        bledy << "Nie można uruchomić serwera na porcie " << port << ": " << blad << Qt::endl;
        return 1;
    }

    // Raz dziennie: nieodebrane rezerwacje wygasają, stare dane znikają (funkcja porzadki w db/schema.sql)
    QTimer porzadki;
    const auto posprzataj = [&baza] {
        baza.wywolaj("porzadki", [](const Baza::Wynik& wynik) {
            if (!wynik.ok) qWarning("Konta i rezerwacje są wyłączone: baza potrzebuje db/aktualizacja-1.6.0.sql, "
                                    "a secrets.txt klucza sb_secret_…");
        });
    };
    QObject::connect(&porzadki, &QTimer::timeout, &program, posprzataj);
    porzadki.start(24 * 60 * 60 * 1000);
    posprzataj();

    wyjscie << "Strona działa: http://localhost:" << serwer.port() << "  (Ctrl+C kończy)" << Qt::endl;
    if (publiczna) wyjscie << "Dla klientów: " << adresStrony << Qt::endl;
    if (publiczna && !poczta->wysyla()) {
        wyjscie << "Bez skrzynki w config.txt konta i rezerwacje są wyłączone" << Qt::endl;
    } else if (!poczta->wysyla()) {
        wyjscie << "Bez skrzynki w config.txt wiadomości do klientów zapisują się w dane/poczta.txt" << Qt::endl;
    }
    return program.exec();
}
