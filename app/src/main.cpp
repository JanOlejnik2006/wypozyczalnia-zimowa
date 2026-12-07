// Sieć wypożyczalni sprzętu zimowego – aplikacja stanowiska w oddziale.
// Uruchamiać z folderu app/ (tam leżą config.txt, dane i raporty).
//
// Tryb testowy: wypozyczalnia --zrzut plik.png [sekundy]
// – po podanym czasie (domyślnie 5 s) zapisuje zrzut okna i kończy (np. do sprawozdania).

#include <QApplication>
#include <QTimer>
#include <memory>

#include "dane/repozytorium_plikowe.h"
#include "gui/ekran_klienci.h"
#include "gui/ekran_przeterminowane.h"
#include "gui/ekran_raporty.h"
#include "gui/ekran_sprzet.h"
#include "gui/ekran_wypozyczenie.h"
#include "gui/ekran_zwrot.h"
#include "gui/okno_glowne.h"
#include "konfiguracja.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "raporty/raporty.h"

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);

    Konfiguracja konfiguracja;
    QString bladKonfiguracji;
    const bool jestKonfiguracja = konfiguracja.wczytaj("config.txt", &bladKonfiguracji);

    Zegar zegar;
    OknoGlowne okno(konfiguracja.oddzial(), konfiguracja.portCzytnika(), zegar);

    // Dane w plikach (app/dane/); Wypozyczalnia zna tylko Repozytorium& – polimorfizm
    RepozytoriumPlikowe repozytorium;
    Wypozyczalnia wypozyczalnia(repozytorium, zegar, konfiguracja.oddzial());
    QString bladDanych;
    const bool saDane = repozytorium.przygotuj(&bladDanych) && wypozyczalnia.wczytaj(&bladDanych);

    // Gotowe ekrany zamiast zaślepek; skan trafia do ekranu, który jest widoczny
    auto* ekranWypozyczenie = new EkranWypozyczenie(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Wypozyczenie, ekranWypozyczenie);
    QObject::connect(ekranWypozyczenie, &EkranWypozyczenie::komunikat, &okno, &OknoGlowne::pokazKomunikat);
    QObject::connect(&okno, &OknoGlowne::tagZeskanowany, ekranWypozyczenie, [&okno, ekranWypozyczenie](const QString& uid) {
        if (okno.aktualnyEkran() == OknoGlowne::Ekran::Wypozyczenie) ekranWypozyczenie->obsluzTag(uid);
    });

    auto* ekranZwrot = new EkranZwrot(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Zwrot, ekranZwrot);
    QObject::connect(ekranZwrot, &EkranZwrot::komunikat, &okno, &OknoGlowne::pokazKomunikat);
    QObject::connect(&okno, &OknoGlowne::tagZeskanowany, ekranZwrot, [&okno, ekranZwrot](const QString& uid) {
        if (okno.aktualnyEkran() == OknoGlowne::Ekran::Zwrot) ekranZwrot->obsluzTag(uid);
    });

    auto* ekranSprzet = new EkranSprzet(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Sprzet, ekranSprzet);
    QObject::connect(ekranSprzet, &EkranSprzet::komunikat, &okno, &OknoGlowne::pokazKomunikat);
    QObject::connect(&okno, &OknoGlowne::tagZeskanowany, ekranSprzet, [&okno, ekranSprzet](const QString& uid) {
        if (okno.aktualnyEkran() == OknoGlowne::Ekran::Sprzet) ekranSprzet->obsluzTag(uid);
    });

    auto* ekranKlienci = new EkranKlienci(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Klienci, ekranKlienci);
    QObject::connect(ekranKlienci, &EkranKlienci::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    okno.ustawEkran(OknoGlowne::Ekran::Przeterminowane, new EkranPrzeterminowane(wypozyczalnia));

    // Raporty przez Raport* – ekran nie wie, który to raport (polimorfizm)
    auto* ekranRaporty = new EkranRaporty(wypozyczalnia);
    ekranRaporty->dodajRaport(std::make_unique<RaportWypozyczen>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPrzeterminowanych>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPrzychodu>());
    okno.ustawEkran(OknoGlowne::Ekran::Raporty, ekranRaporty);
    QObject::connect(ekranRaporty, &EkranRaporty::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    if (!jestKonfiguracja) {
        okno.pokazKomunikat(bladKonfiguracji, true);
    } else if (!saDane) {
        okno.pokazKomunikat("Błąd danych: " + bladDanych, true);
    } else {
        okno.pokazKomunikat(QString("Wczytano: %1 szt. sprzętu, %2 klientów, %3 wypożyczeń")
                                .arg(wypozyczalnia.sprzet().size())
                                .arg(wypozyczalnia.klienci().size())
                                .arg(wypozyczalnia.wypozyczenia().size()));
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
