// Strona WWW z dostępnością sprzętu – program serwera.
// Uruchamiać z folderu app/ (tam leżą config.txt, secrets.txt i dane/): ./build/www/strona_www
// Godziny otwarcia, telefony i miejsca oddziałów na mapie: dane/oddzialy.txt
//
// Opcje: --port 8080, --siec (dostęp z innych komputerów w sieci; bez tego tylko ten komputer)

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

#include "dane/repozytorium_plikowe.h"
#include "konfiguracja.h"
#include "serwer_www.h"

int main(int argc, char* argv[])
{
    QCoreApplication program(argc, argv);
    QTextStream wyjscie(stdout);
    QTextStream bledy(stderr);

    QCommandLineParser parser;
    parser.setApplicationDescription("Strona WWW z dostępnością sprzętu w oddziałach");
    parser.addHelpOption();
    const QCommandLineOption opcjaPort("port", "Port serwera (domyślnie 8080)", "numer", "8080");
    const QCommandLineOption opcjaSiec("siec", "Dostęp z innych komputerów w sieci lokalnej");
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

    QFile strona(":/index.html");
    if (!strona.open(QIODevice::ReadOnly)) {
        bledy << "Brak strony w programie" << Qt::endl;
        return 1;
    }

    // Te same pliki, z których korzysta aplikacja; brakujące skopiują się z danych przykładowych
    RepozytoriumPlikowe pliki;
    SerwerWww serwer(konfiguracja.serwerUrl(), klucz, strona.readAll(), pliki);
    QString blad;
    if (!pliki.przygotuj(&blad, konfiguracja.oddzial()) || !serwer.wczytajPliki(&blad)) {
        bledy << "Błąd w danych: " << blad << Qt::endl;
        return 1;
    }
    if (!serwer.uruchom(parser.isSet(opcjaSiec) ? QHostAddress(QHostAddress::Any) : QHostAddress(QHostAddress::LocalHost),
                        port, &blad)) {
        bledy << "Nie można uruchomić serwera na porcie " << port << ": " << blad << Qt::endl;
        return 1;
    }
    wyjscie << "Strona działa: http://localhost:" << serwer.port() << "  (Ctrl+C kończy)" << Qt::endl;
    return program.exec();
}
