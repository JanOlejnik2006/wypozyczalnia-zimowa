// Sieć wypożyczalni sprzętu zimowego – aplikacja stanowiska w oddziale.
// Uruchamiać z folderu app/ (tam leżą config.txt, dane i raporty).
//
// Tryb testowy: wypozyczalnia --zrzut plik.png [sekundy]
// – po podanym czasie (domyślnie 5 s) zapisuje zrzut okna i kończy (np. do sprawozdania).

#include <QApplication>
#include <QTimer>

#include "gui/okno_glowne.h"
#include "konfiguracja.h"
#include "logika/zegar.h"

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);

    Konfiguracja konfiguracja;
    QString bladKonfiguracji;
    const bool jestKonfiguracja = konfiguracja.wczytaj("config.txt", &bladKonfiguracji);

    Zegar zegar;
    OknoGlowne okno(konfiguracja.oddzial(), konfiguracja.portCzytnika(), zegar);
    if (!jestKonfiguracja) {
        okno.pokazKomunikat(bladKonfiguracji, true);
    }
    okno.show();

    if (argc >= 3 && QString(argv[1]) == "--zrzut") {
        const QString plik = argv[2];
        const int sekundy = argc >= 4 ? QString(argv[3]).toInt() : 5;
        QTimer::singleShot(sekundy * 1000, &okno, [&okno, &aplikacja, plik] {
            okno.grab().save(plik);
            aplikacja.quit();
        });
    }

    return aplikacja.exec();
}
