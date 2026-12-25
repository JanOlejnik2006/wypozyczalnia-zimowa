// Sieć wypożyczalni sprzętu zimowego – aplikacja stanowiska w oddziale.
// Uruchamiać z folderu app/ (tam leżą config.txt, dane i raporty).
//
// Tryb testowy: wypozyczalnia --zrzut plik.png [sekundy]
// – bez logowania; po podanym czasie (domyślnie 5 s) zapisuje zrzut okna i kończy (np. do sprawozdania).

#include <QApplication>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QTimer>
#include <memory>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/serwer_supabase.h"
#include "dane/siec_oddzialow.h"
#include "gui/ekran_dzis.h"
#include "gui/ekran_klienci.h"
#include "gui/ekran_oddzialy.h"
#include "gui/ekran_przeterminowane.h"
#include "gui/ekran_raporty.h"
#include "gui/ekran_rezerwacje.h"
#include "gui/ekran_sprzet.h"
#include "gui/ekran_wypozyczenie.h"
#include "gui/ekran_zwrot.h"
#include "gui/kierunek_skanu.h"
#include "gui/okno_glowne.h"
#include "gui/okno_logowania.h"
#include "gui/polskie_przyciski.h"
#include "konfiguracja.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "raporty/raporty.h"
#include "symulacja/pokaz.h"
#include "symulacja/repozytorium_pokazu.h"

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);
    PolskiePrzyciski przyciski;
    aplikacja.installTranslator(&przyciski);

    Konfiguracja konfiguracja;
    QString bladKonfiguracji;
    const bool jestKonfiguracja = konfiguracja.wczytaj("config.txt", &bladKonfiguracji);

    const bool zrzut = argc >= 3 && QString(argv[1]) == "--zrzut";

    // Każda zmiana zapisuje cały plik, więc drugie okno kasowałoby to, co wpisano w pierwszym.
    // Blokada po programie, który już nie działa (awaria, brak prądu), daje się usunąć.
    QDir().mkpath("dane");
    QLockFile blokada("dane/program.lock");
    blokada.setStaleLockTime(0);
    if (!blokada.tryLock() && blokada.error() == QLockFile::LockFailedError
        && !(blokada.removeStaleLockFile() && blokada.tryLock())) {
        const QString opis = "Program jest już otwarty na tym komputerze. Przejdź do tamtego okna.";
        if (zrzut) {
            qCritical("%s", qPrintable(opis));   // bez okienka, które czekałoby na kliknięcie
        } else {
            QMessageBox::information(nullptr, "Wypożyczalnia", opis);
        }
        return 1;
    }

    // Dane w plikach (app/dane/); Wypozyczalnia zna tylko Repozytorium& – polimorfizm
    Zegar zegar;
    RepozytoriumPlikowe pliki;
    RepozytoriumPokazu repozytorium(pliki);   // poza pokazem (symulacja/pokaz.h) przekazuje wszystko do plików
    Wypozyczalnia wypozyczalnia(repozytorium, zegar, konfiguracja.oddzial());
    QString bladDanych;
    if (!pliki.przygotuj(&bladDanych, konfiguracja.oddzial()) || !wypozyczalnia.wczytaj(&bladDanych)) {
        // Z pustymi listami nie ma jak pracować – najpierw trzeba poprawić plik
        const QString opis = "Nie można wczytać danych:\n" + bladDanych + "\n\nPopraw dane w folderze "
                             + QDir::toNativeSeparators(QDir("dane").absolutePath())
                             + " i uruchom program ponownie.";
        if (zrzut) {
            qCritical("%s", qPrintable(opis));   // bez okienka, które czekałoby na kliknięcie
        } else {
            QMessageBox::critical(nullptr, "Błąd danych", opis);
        }
        return 1;
    }
    // Kopia z początku dnia, zanim cokolwiek się zmieni
    QString bladKopii;
    if (!zrzut) pliki.zrobKopie(QDate::currentDate(), &bladKopii);
    // RODO: dane klientów sprzed ponad 6 lat znikają same
    const int usunietych = zrzut ? 0 : wypozyczalnia.usunStareDane(&bladDanych);

    // Logowanie przed oknem głównym – bez zalogowanego pracownika aplikacja się nie otwiera
    std::vector<Pracownik> pracownicy;
    QString nazwaPracownika;
    if (!zrzut) {
        QString bladPracownikow;
        if (!repozytorium.wczytajPracownikow(pracownicy, &bladPracownikow)) {
            QMessageBox::critical(nullptr, "Logowanie", "Nie można wczytać pracowników:\n" + bladPracownikow);
            return 1;
        }
        // Zamknięcie okna logowania (jedynego w tej chwili) nie może zakończyć aplikacji
        aplikacja.setQuitOnLastWindowClosed(false);
        OknoLogowania logowanie(pracownicy);
        if (logowanie.exec() != QDialog::Accepted) {
            return 0;
        }
        aplikacja.setQuitOnLastWindowClosed(true);
        wypozyczalnia.ustawPracownika(logowanie.pracownik().login());
        nazwaPracownika = logowanie.pracownik().pelneNazwisko();
    }

    OknoGlowne okno(konfiguracja.oddzial(), konfiguracja.portCzytnika(), zegar);
    if (!nazwaPracownika.isEmpty()) {
        okno.ustawPracownika(nazwaPracownika);
    }
    QObject::connect(&okno, &OknoGlowne::zmianaPracownika, &okno, [&okno, &wypozyczalnia, &pracownicy] {
        if (pracownicy.empty()) return;
        OknoLogowania logowanie(pracownicy, wypozyczalnia.pracownik(), &okno);
        if (logowanie.exec() != QDialog::Accepted) return;   // zostaje poprzedni pracownik
        wypozyczalnia.ustawPracownika(logowanie.pracownik().login());
        okno.ustawPracownika(logowanie.pracownik().pelneNazwisko());
        okno.pokazKomunikat("Zalogowano: " + logowanie.pracownik().pelneNazwisko());
    });

    // Synchronizacja z serwerem: każda zmiana trafia do kolejki (plik), serwer wysyła ją, gdy jest internet
    KolejkaSync kolejka("dane/kolejka_sync.txt", konfiguracja.oddzial());
    QString bladKolejki;
    const bool jestKolejka = kolejka.wczytaj(&bladKolejki);
    if (jestKolejka) {
        wypozyczalnia.ustawKolejke(&kolejka);
    }
    Konfiguracja sekrety;
    sekrety.wczytaj(konfiguracja.plikKlucza());
    const QString kluczSerwera = sekrety.wartosc("supabase_klucz");
    std::unique_ptr<SerwerSupabase> serwer;
    std::unique_ptr<SiecOddzialow> siec;   // inne oddziały – tylko online
    if (jestKolejka && !konfiguracja.serwerUrl().isEmpty() && !kluczSerwera.isEmpty()) {
        serwer = std::make_unique<SerwerSupabase>(konfiguracja.serwerUrl(), kluczSerwera, kolejka);
        siec = std::make_unique<SiecOddzialow>(konfiguracja.serwerUrl(), kluczSerwera, wypozyczalnia, kolejka);
    }
    std::unique_ptr<Pokaz> pokaz;
    auto odswiezStanSerwera = [&okno, &kolejka, &serwer, &pokaz, jestKolejka, &bladKolejki] {
        if (pokaz && pokaz->trwa()) {
            okno.ustawStanSerwera("Serwer: odłączony na czas pokazu", false, "Dane pokazu nie idą na serwer");
            return;
        }
        if (!jestKolejka) {
            okno.ustawStanSerwera("Serwer: błąd kolejki", true, bladKolejki);
            return;
        }
        const QString wKolejce = kolejka.pusta() ? QString() : QString(" · w kolejce: %1").arg(kolejka.rozmiar());
        if (!serwer) {
            okno.ustawStanSerwera("Serwer: wyłączony" + wKolejce, false,
                                  "Brak serwer_url w config.txt albo supabase_klucz w secrets.txt – "
                                  "operacje czekają w dane/kolejka_sync.txt");
            return;
        }
        const bool online = serwer->stan() == SerwerSupabase::Stan::Online;
        const QString opis = serwer->stan() == SerwerSupabase::Stan::Blad ? "błąd" : serwer->opisStanu();
        okno.ustawStanSerwera("Serwer: " + opis + wKolejce, !online && serwer->stan() != SerwerSupabase::Stan::Laczenie,
                              serwer->opisStanu());
    };
    QObject::connect(&kolejka, &KolejkaSync::zmieniono, &okno, odswiezStanSerwera);
    if (serwer) {
        QObject::connect(serwer.get(), &SerwerSupabase::stanZmieniony, &okno, odswiezStanSerwera);
    }
    odswiezStanSerwera();

    // Gotowe ekrany zamiast zaślepek
    auto* ekranDzis = new EkranDzis(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Dzis, ekranDzis);

    auto* ekranWypozyczenie = new EkranWypozyczenie(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Wypozyczenie, ekranWypozyczenie);
    QObject::connect(ekranWypozyczenie, &EkranWypozyczenie::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    auto* ekranRezerwacje = new EkranRezerwacje(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Rezerwacje, ekranRezerwacje);
    QObject::connect(ekranRezerwacje, &EkranRezerwacje::komunikat, &okno, &OknoGlowne::pokazKomunikat);
    QObject::connect(ekranRezerwacje, &EkranRezerwacje::naDzis, &okno, [&okno, ekranDzis](int ile) {
        okno.ustawLicznik(OknoGlowne::Ekran::Rezerwacje, ile);
        ekranDzis->odswiez();
    });
    const auto wydajRezerwacje = [&okno, ekranWypozyczenie](const Rezerwacja& r) {
        okno.przejdzDo(OknoGlowne::Ekran::Wypozyczenie);
        ekranWypozyczenie->zacznijRezerwacje(r);
    };
    QObject::connect(ekranRezerwacje, &EkranRezerwacje::wydaj, &okno, wydajRezerwacje);
    QObject::connect(ekranDzis, &EkranDzis::wydaj, &okno, wydajRezerwacje);

    auto* ekranZwrot = new EkranZwrot(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Zwrot, ekranZwrot);
    QObject::connect(ekranZwrot, &EkranZwrot::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    auto* ekranSprzet = new EkranSprzet(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Sprzet, ekranSprzet);
    QObject::connect(ekranSprzet, &EkranSprzet::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    auto* ekranKlienci = new EkranKlienci(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Klienci, ekranKlienci);
    QObject::connect(ekranKlienci, &EkranKlienci::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    auto* ekranPrzeterminowane = new EkranPrzeterminowane(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Przeterminowane, ekranPrzeterminowane);

    auto* ekranOddzialy = new EkranOddzialy(wypozyczalnia);
    okno.ustawEkran(OknoGlowne::Ekran::Oddzialy, ekranOddzialy);
    QObject::connect(ekranOddzialy, &EkranOddzialy::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    // Skan: zakładka, która nie obsługuje skanowania, ustępuje tej, na której ze sprzętem coś się da zrobić
    QObject::connect(&okno, &OknoGlowne::tagZeskanowany, &okno, [=, &okno, &wypozyczalnia](const QString& uid) {
        const OknoGlowne::Ekran otwarty = okno.aktualnyEkran();
        const bool pusty = otwarty == OknoGlowne::Ekran::Wypozyczenie ? ekranWypozyczenie->pusty() : ekranZwrot->pusty();
        const OknoGlowne::Ekran ekran = ekranDlaSkanu(wypozyczalnia, uid, otwarty, pusty);
        okno.przejdzDo(ekran);
        switch (ekran) {
        case OknoGlowne::Ekran::Wypozyczenie: ekranWypozyczenie->obsluzTag(uid); break;
        case OknoGlowne::Ekran::Zwrot: ekranZwrot->obsluzTag(uid); break;
        case OknoGlowne::Ekran::Oddzialy: ekranOddzialy->obsluzTag(uid); break;
        default: ekranSprzet->obsluzTag(uid); break;
        }
    });

    // Przejścia między ekranami
    const auto otworzWypozyczenie = [=, &okno](const QString& id) {
        okno.przejdzDo(OknoGlowne::Ekran::Zwrot);
        ekranZwrot->otworz(id);
    };
    QObject::connect(ekranKlienci, &EkranKlienci::otworz, &okno, otworzWypozyczenie);
    QObject::connect(ekranDzis, &EkranDzis::otworz, &okno, otworzWypozyczenie);
    QObject::connect(ekranPrzeterminowane, &EkranPrzeterminowane::otworz, &okno, otworzWypozyczenie);
    QObject::connect(ekranKlienci, &EkranKlienci::wypozycz, &okno, [=, &okno](const QString& idKlienta) {
        okno.przejdzDo(OknoGlowne::Ekran::Wypozyczenie);
        ekranWypozyczenie->pokazKlienta(idKlienta);
    });

    // Pulpit i liczba spóźnionych na zakładce: po każdej zmianie danych i co minutę (wypożyczenia na godziny)
    QObject::connect(ekranPrzeterminowane, &EkranPrzeterminowane::ile, &okno, [&okno](int ile) {
        okno.ustawLicznik(OknoGlowne::Ekran::Przeterminowane, ile);
    });
    const auto odswiezDzis = [=] {
        ekranPrzeterminowane->odswiez();
        ekranDzis->odswiez();
    };
    odswiezDzis();
    QObject::connect(&kolejka, &KolejkaSync::zmieniono, &okno, odswiezDzis);
    QTimer coMinute;
    QObject::connect(&coMinute, &QTimer::timeout, &okno, odswiezDzis);
    coMinute.start(60 * 1000);

    // Raporty przez Raport* – ekran nie wie, który to raport (polimorfizm)
    auto* ekranRaporty = new EkranRaporty(wypozyczalnia);
    ekranRaporty->dodajRaport(std::make_unique<RaportWypozyczen>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPrzeterminowanych>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPrzychodu>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPopularnosci>());
    ekranRaporty->dodajRaport(std::make_unique<RaportStanuMagazynu>());
    okno.ustawEkran(OknoGlowne::Ekran::Raporty, ekranRaporty);
    QObject::connect(ekranRaporty, &EkranRaporty::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    // Symulacja ruchu na prezentację (menu w trybie debugowania). Dane są wtedy na niby, więc bez serwera.
    const auto podlaczSiec = [=](SiecOddzialow* zrodlo) {
        ekranWypozyczenie->ustawSiec(zrodlo);
        ekranRezerwacje->ustawSiec(zrodlo);
        ekranZwrot->ustawSiec(zrodlo);
        ekranOddzialy->ustawSiec(zrodlo);
    };
    pokaz = std::make_unique<Pokaz>(okno, wypozyczalnia, repozytorium, jestKolejka ? &kolejka : nullptr);
    pokaz->dodajEkran(ekranDzis, [=] { ekranDzis->odswiez(); });
    pokaz->dodajEkran(ekranZwrot, [=] { ekranZwrot->odswiez(); });
    pokaz->dodajEkran(ekranSprzet, [=] { ekranSprzet->odswiez(); });
    pokaz->dodajEkran(ekranKlienci, [=] { ekranKlienci->odswiez(); });
    pokaz->dodajEkran(ekranPrzeterminowane, [=] { ekranPrzeterminowane->odswiez(); });
    pokaz->dodajEkran(ekranRaporty, [=] { ekranRaporty->pokazPodglad(); });
    QObject::connect(pokaz.get(), &Pokaz::zmieniono, &okno, [=, &siec](bool trwa) {
        podlaczSiec(trwa ? nullptr : siec.get());
        ekranWypozyczenie->wyczysc();   // zaczęte formularze dotyczą poprzednich danych
        ekranZwrot->wyczysc();
        odswiezStanSerwera();
    });

    // Zmiany zrobione przez inne oddziały – po każdej udanej synchronizacji
    if (siec) {
        podlaczSiec(siec.get());
        QObject::connect(serwer.get(), &SerwerSupabase::zsynchronizowano, ekranRezerwacje, &EkranRezerwacje::pobierz);
        QObject::connect(serwer.get(), &SerwerSupabase::zsynchronizowano, ekranOddzialy, &EkranOddzialy::pobierz);
        QObject::connect(serwer.get(), &SerwerSupabase::zsynchronizowano, siec.get(), [&siec, &pokaz] {
            if (!pokaz->trwa()) siec->pobierzZmiany();
        });
        QObject::connect(siec.get(), &SiecOddzialow::zmieniono, &okno, [=, &okno](const QStringList& opisy) {
            ekranZwrot->odswiez();
            ekranSprzet->odswiez();
            odswiezDzis();
            okno.pokazKomunikat(opisy.size() == 1 ? "Z serwera: " + opisy.first()
                                                  : QString("Z serwera: %1 zmian, m.in. %2").arg(opisy.size()).arg(opisy.first()));
        });
    }
    if (serwer) {
        serwer->uruchom();
    }

    if (!jestKonfiguracja) {
        okno.pokazKomunikat(bladKonfiguracji, true);
    } else if (!bladKopii.isEmpty()) {
        okno.pokazKomunikat(bladKopii, true);
    } else {
        okno.pokazKomunikat(QString("Wczytano: %1 szt. sprzętu, %2 klientów, %3 wypożyczeń")
                                .arg(wypozyczalnia.sprzet().size())
                                .arg(wypozyczalnia.klienci().size())
                                .arg(wypozyczalnia.wypozyczenia().size())
                            + (usunietych ? QString(". Usunięto dane klientów sprzed ponad %1 lat: %2")
                                                .arg(Wypozyczalnia::LATA_DANYCH).arg(usunietych)
                                          : QString()));
    }
    okno.show();

    if (zrzut) {
        const QString plik = argv[2];
        const int sekundy = argc >= 4 ? QString(argv[3]).toInt() : 5;
        QTimer::singleShot(sekundy * 1000, &okno, [&okno, &aplikacja, plik] {
            okno.grab().save(plik);
            aplikacja.quit();
        });
    }

    return aplikacja.exec();
}
