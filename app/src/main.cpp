// Sieć wypożyczalni sprzętu zimowego – aplikacja stanowiska w oddziale.
// Uruchamiać z folderu app/ (tam leżą config.txt, dane i raporty).
//
// Tryb testowy: wypozyczalnia --zrzut plik.png [sekundy]
// – bez logowania; po podanym czasie (domyślnie 5 s) zapisuje zrzut okna i kończy (np. do sprawozdania).

#include <QApplication>
#include <QDir>
#include <QInputDialog>
#include <QLocale>
#include <QLockFile>
#include <QFile>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <memory>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/serwer_supabase.h"
#include "dane/siec_oddzialow.h"
#include "gui/blokada.h"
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
#include "gui/klucz_danych.h"
#include "gui/okno_cennika.h"
#include "gui/okno_glowne.h"
#include "gui/okno_kierownika.h"
#include "gui/okno_logowania.h"
#include "gui/okno_pinu.h"
#include "gui/okno_pracownikow.h"
#include "gui/polskie_przyciski.h"
#include "gui/wyglad.h"
#include "dane/sejf_kluczy.h"
#include "konfiguracja.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"
#include "raporty/raporty.h"
#include "symulacja/pokaz.h"
#include "symulacja/repozytorium_pokazu.h"

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);
    PolskiePrzyciski przyciski;
    aplikacja.installTranslator(&przyciski);
    QLocale::setDefault(QLocale(QLocale::Polish, QLocale::Poland));   // daty i kwoty po polsku także na obcojęzycznym systemie
    Wyglad::zastosuj();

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
    // Dane osobowe w plikach są zaszyfrowane kluczem, który trzyma system
    KluczDanych::Wynik klucz;
    const auto odczytajKlucz = [&] {
        klucz = KluczDanych::przygotuj(*SejfKluczy::systemowy(), "dane", !zrzut);
        bladDanych = klucz.blad;
        if (klucz.szyfr) pliki.ustawSzyfr(*klucz.szyfr);
        return klucz.blad.isEmpty();
    };
    if (!pliki.przygotuj(&bladDanych, konfiguracja.oddzial()) || !odczytajKlucz() || !wypozyczalnia.wczytaj(&bladDanych)) {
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
    const Zaplecze& zaplecze = wypozyczalnia.zaplecze();
    QString nazwaPracownika;
    // Nowa osoba ustawia PIN przy pierwszym logowaniu, a kierownik nie może zostać przy łatwym, np. przykładowym
    const auto maWlasnyPin = [&wypozyczalnia](const OknoLogowania& logowanie, QWidget* rodzic) {
        const Pracownik& p = logowanie.pracownik();
        if (p.maPin() && !(p.kierownik() && p.maLatwyPin())) return true;
        return OknoPinu(wypozyczalnia.zaplecze(), p, logowanie.pin(), rodzic).exec() == QDialog::Accepted;
    };
    if (!zrzut) {
        QString bladPracownikow;
        std::vector<Pracownik> pracownicy;
        if (!repozytorium.wczytajPracownikow(pracownicy, &bladPracownikow)) {
            QMessageBox::critical(nullptr, "Logowanie", "Nie można wczytać pracowników:\n" + bladPracownikow);
            return 1;
        }
        // Zamknięcie okna logowania (jedynego w tej chwili) nie może zakończyć aplikacji
        aplikacja.setQuitOnLastWindowClosed(false);
        if (!zaplecze.jestKierownik() && OknoKierownika(wypozyczalnia.zaplecze()).exec() != QDialog::Accepted) {
            return 0;
        }
        OknoLogowania logowanie(zaplecze.pracownicy());
        do {   // rezygnacja z ustawiania PIN-u wraca do logowania
            if (logowanie.exec() != QDialog::Accepted) return 0;
        } while (!maWlasnyPin(logowanie, nullptr));
        aplikacja.setQuitOnLastWindowClosed(true);
        wypozyczalnia.ustawPracownika(logowanie.pracownik().login());
        nazwaPracownika = logowanie.pracownik().pelneNazwisko();
    }

    OknoGlowne okno(konfiguracja.oddzial(), konfiguracja.portCzytnika(), zegar);
    if (!nazwaPracownika.isEmpty()) {
        okno.ustawPracownika(nazwaPracownika);
    }
    const auto zaloguj = [&okno, &wypozyczalnia, &zaplecze, maWlasnyPin](OknoLogowania::Rodzaj rodzaj) {
        OknoLogowania logowanie(zaplecze.pracownicy(), wypozyczalnia.pracownik(), &okno, rodzaj);
        if (logowanie.exec() != QDialog::Accepted || !maWlasnyPin(logowanie, &okno)) return false;   // zostaje poprzedni pracownik
        wypozyczalnia.ustawPracownika(logowanie.pracownik().login());
        okno.ustawPracownika(logowanie.pracownik().pelneNazwisko());
        okno.pokazKomunikat("Zalogowano: " + logowanie.pracownik().pelneNazwisko());
        return true;
    };
    QObject::connect(&okno, &OknoGlowne::zmianaPracownika, &okno, [zaloguj, &zaplecze] {
        if (!zaplecze.pracownicy().empty()) zaloguj(OknoLogowania::Rodzaj::Logowanie);
    });

    QObject::connect(&okno, &OknoGlowne::zmianaPinu, &okno, [&okno, &wypozyczalnia, &zaplecze] {
        for (const Pracownik& p : zaplecze.pracownicy()) {
            if (p.login() != wypozyczalnia.pracownik()) continue;
            if (OknoPinu(wypozyczalnia.zaplecze(), p, {}, &okno).exec() == QDialog::Accepted) okno.pokazKomunikat("Zmieniono PIN");
            return;
        }
    });

    // Synchronizacja z serwerem: każda zmiana trafia do kolejki (plik), serwer wysyła ją, gdy jest internet
    KolejkaSync kolejka("dane/kolejka_sync.txt", konfiguracja.oddzial());
    if (klucz.szyfr) kolejka.ustawSzyfr(*klucz.szyfr);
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
#ifndef Q_OS_WIN
    // Inne konta na tym komputerze nie zajrzą do klucza ani do danych (na Windowsie pilnuje tego folder użytkownika)
    const auto tylkoWlasciciel = QFile::ReadOwner | QFile::WriteOwner;
    if (QFile::exists(konfiguracja.plikKlucza())) QFile::setPermissions(konfiguracja.plikKlucza(), tylkoWlasciciel);
    if (!zrzut) QFile::setPermissions("dane", tylkoWlasciciel | QFile::ExeOwner);
#endif
    const bool nieszyfrowany = !konfiguracja.serwerUrl().isEmpty() && !konfiguracja.serwerSzyfrowany();
    if (jestKolejka && !nieszyfrowany && !konfiguracja.serwerUrl().isEmpty() && !kluczSerwera.isEmpty()) {
        serwer = std::make_unique<SerwerSupabase>(konfiguracja.serwerUrl(), kluczSerwera, kolejka);
        siec = std::make_unique<SiecOddzialow>(konfiguracja.serwerUrl(), kluczSerwera, wypozyczalnia, kolejka);
    }
    std::unique_ptr<Pokaz> pokaz;
    auto odswiezStanSerwera = [&okno, &kolejka, &serwer, &pokaz, jestKolejka, nieszyfrowany, &bladKolejki] {
        if (pokaz && pokaz->trwa()) {
            okno.ustawStanSerwera("Serwer: odłączony na czas pokazu", false, "Dane pokazu nie idą na serwer");
            return;
        }
        if (!jestKolejka) {
            okno.ustawStanSerwera("Serwer: błąd kolejki", true, bladKolejki);
            return;
        }
        const QString wKolejce = kolejka.pusta() ? QString() : QString(" · w kolejce: %1").arg(kolejka.rozmiar());
        if (nieszyfrowany) {
            okno.ustawStanSerwera("Serwer: adres bez https" + wKolejce, true,
                                  "serwer_url w config.txt musi zaczynać się od https:// – inaczej dane klientów szłyby siecią otwarcie");
            return;
        }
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
    QObject::connect(ekranDzis, &EkranDzis::komunikat, &okno, &OknoGlowne::pokazKomunikat);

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
    ekranRaporty->dodajRaport(std::make_unique<RaportNieuzywanych>());
    ekranRaporty->dodajRaport(std::make_unique<RaportBrakow>());
    ekranRaporty->dodajRaport(std::make_unique<RaportPracownikow>());
    ekranRaporty->dodajRaport(std::make_unique<RaportKasy>());
    okno.ustawEkran(OknoGlowne::Ekran::Raporty, ekranRaporty);
    QObject::connect(ekranRaporty, &EkranRaporty::komunikat, &okno, &OknoGlowne::pokazKomunikat);

    // Symulacja ruchu na prezentację (menu w trybie debugowania). Dane są wtedy na niby, więc bez serwera.
    const auto podlaczSiec = [=](SiecOddzialow* zrodlo) {
        ekranWypozyczenie->ustawSiec(zrodlo);
        ekranRezerwacje->ustawSiec(zrodlo);
        ekranZwrot->ustawSiec(zrodlo);
        ekranOddzialy->ustawSiec(zrodlo);
    };
    pokaz = std::make_unique<Pokaz>(okno, wypozyczalnia, repozytorium, jestKolejka ? &kolejka : nullptr, zegar);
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

    // Blokada: ręczna i po kilku minutach bez ruchu. Dane klientów znikają z ekranu, program działa dalej.
    bool zablokowany = false;
    const auto zablokuj = [&] {
        if (zablokowany || zaplecze.pracownicy().empty() || pokaz->trwa()) return;
        zablokowany = true;
        okno.centralWidget()->hide();
        // Otwartych okienek nie można schować, bo by się zamknęły – na czas blokady są przezroczyste
        QWidgetList okienka;
        for (QWidget* o : QApplication::topLevelWidgets()) {
            if (o != &okno && o->isVisible()) okienka << o;
        }
        for (QWidget* o : std::as_const(okienka)) o->setWindowOpacity(0.0);
        const bool wrocil = zaloguj(OknoLogowania::Rodzaj::Blokada);
        for (QWidget* o : std::as_const(okienka)) o->setWindowOpacity(1.0);
        zablokowany = false;
        if (wrocil) {
            okno.centralWidget()->show();
        } else {
            QCoreApplication::exit(0);   // „Zamknij program”; okienka otwarte pod blokadą też się zamykają
        }
    };
    Blokada blokadaProgramu([&]() -> qint64 { return zrzut ? 0 : wypozyczalnia.cennik().zasady().blokadaMinut * 60'000LL; });
    QObject::connect(&blokadaProgramu, &Blokada::bezczynnosc, &okno, zablokuj);
    QObject::connect(&okno, &OknoGlowne::blokowanie, &okno, zablokuj);
    QObject::connect(&okno, &OknoGlowne::skan, &blokadaProgramu, &Blokada::ruch);

    // Tylko dla kierownika: cennik, pracownicy, powrót do kopii danych
    // (gdy na liście jest administrator, powrót do kopii jest tylko dla niego – stara kopia przywraca też stare role)
    const auto kierownik = [&] {
        if (zaplecze.kierownik()) return true;
        QMessageBox::information(&okno, "Tylko dla kierownika", "To może zmienić tylko kierownik. Zaloguj się jako on: Plik → Zmień pracownika.");
        return false;
    };
    QObject::connect(&okno, &OknoGlowne::zmianaCennika, &okno, [&] {
        if (!kierownik() || OknoCennika(wypozyczalnia, &okno).exec() != QDialog::Accepted) return;
        ekranWypozyczenie->odswiez();
        okno.pokazKomunikat("Zapisano cennik i godziny otwarcia");
    });
    QObject::connect(&okno, &OknoGlowne::listaPracownikow, &okno, [&] {
        if (!kierownik()) return;
        OknoPracownikow(wypozyczalnia.zaplecze(), &okno).exec();
        okno.ustawPracownika(zaplecze.nazwaPracownika(wypozyczalnia.pracownik()));
    });
    QObject::connect(&okno, &OknoGlowne::kodZapasowy, &okno, [&] {
        if (!kierownik()) return;
        if (!klucz.szyfr) {
            QMessageBox::information(&okno, "Kod zapasowy do danych", "Dane na tym komputerze nie są zaszyfrowane, więc nie ma kodu.");
            return;
        }
        // Program mógł zostać otwarty bez opieki, a kod otwiera dane wszystkich klientów – stąd jeszcze raz PIN
        bool ok = false;
        const QString pin = QInputDialog::getText(&okno, "Kod zapasowy do danych", "Twój PIN:", QLineEdit::Password, {}, &ok);
        if (!ok) return;
        const std::vector<Pracownik>& znani = zaplecze.pracownicy();
        if (std::any_of(znani.begin(), znani.end(), [&](const Pracownik& p) { return p.login() == wypozyczalnia.pracownik() && p.pinPoprawny(pin); })) {
            KluczDanych::pokazKod(*klucz.szyfr, &okno);
        } else {
            QMessageBox::warning(&okno, "Kod zapasowy do danych", "Zły PIN.");
        }
    });
    QObject::connect(&okno, &OknoGlowne::przywracanieKopii, &okno, [&] {
        const QString tytul = "Przywracanie danych z kopii";
        const QStringList kopie = pliki.kopie();
        if (pokaz->trwa() || kopie.isEmpty()) {
            QMessageBox::information(&okno, tytul, kopie.isEmpty() ? "Nie ma jeszcze żadnej kopii." : "Najpierw zakończ pokaz.");
            return;
        }
        if (!kierownik()) return;
        if (!zaplecze.pelneUprawnienia()) {
            QMessageBox::information(&okno, "Tylko dla administratora", "Kopię danych może przywrócić tylko administrator.");
            return;
        }
        bool ok = false;
        const QString nazwa = QInputDialog::getItem(&okno, tytul, "Kopia z początku dnia (albo sprzed poprzedniego przywracania):", kopie, 0, false, &ok);
        if (!ok) return;
        QMessageBox pytanie(QMessageBox::Warning, tytul,
                            "Wrócić do danych z kopii " + nazwa + "?\n\nWszystko, co zapisano na tym komputerze później, zniknie z programu: "
                            "wypożyczenia, zwroty, klienci, płatności. Obecne dane zostaną najpierw odłożone jako osobna kopia, więc da się do nich wrócić. "
                            "Na serwerze nic się nie cofa.",
                            QMessageBox::NoButton, &okno);
        const QPushButton* tak = pytanie.addButton("Przywróć", QMessageBox::AcceptRole);
        pytanie.addButton("Anuluj", QMessageBox::RejectRole);
        pytanie.exec();
        if (pytanie.clickedButton() != tak) return;
        QString blad;
        const bool skopiowane = pliki.przywrocKopie(nazwa, &blad);
        if (!skopiowane || !wypozyczalnia.wczytaj(&blad)) {
            // Najnowsza „przed” to dane sprzed tej próby; w pamięci dalej są one
            QMessageBox::critical(&okno, tytul, "Nie udało się: " + blad);
            const QStringList obecne = pliki.kopie().filter("przed");
            if (obecne.size() > kopie.filter("przed").size()) pliki.przywrocKopie(obecne.first());
            return;
        }
        ekranWypozyczenie->wyczysc();
        ekranZwrot->wyczysc();
        for (const std::function<void()>& odswiez : {std::function<void()>([=] { ekranZwrot->odswiez(); }), std::function<void()>([=] { ekranSprzet->odswiez(); }),
                                                     std::function<void()>([=] { ekranKlienci->odswiez(); }), std::function<void()>([=] { ekranRaporty->pokazPodglad(); }),
                                                     std::function<void()>(odswiezDzis)}) {
            odswiez();
        }
        okno.pokazKomunikat("Przywrócono dane z kopii " + nazwa);
        if (!zaplecze.jestKierownik()) {   // kopia z czasu bez ról; zalogowany właśnie był kierownikiem
            if (OknoKierownika(wypozyczalnia.zaplecze(), &okno).exec() != QDialog::Accepted) {
                QCoreApplication::exit(0);
                return;
            }
        }
        if (zaplecze.nazwaPracownika(wypozyczalnia.pracownik()) == wypozyczalnia.pracownik()) zablokuj();   // nie ma go już na liście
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
    if (!zrzut) {
        okno.restoreGeometry(Wyglad::ustawienia().value("okno").toByteArray());
        QObject::connect(&aplikacja, &QCoreApplication::aboutToQuit, &okno, [&okno] {
            Wyglad::ustawienia().setValue("okno", okno.saveGeometry());
        });
    }
    okno.show();
    if (!klucz.ostrzezenie.isEmpty()) {
        QTimer::singleShot(0, &okno, [&] { QMessageBox::warning(&okno, "Szyfrowanie danych klientów", klucz.ostrzezenie); });
    } else if (klucz.szyfr && !zrzut && zaplecze.kierownik() && !KluczDanych::kodZapisany(*klucz.szyfr)) {
        QTimer::singleShot(0, &okno, [&] { KluczDanych::pokazKod(*klucz.szyfr, &okno); });   // zaraz po zalogowaniu PIN-em
    }

    // --symulacja [ile razy szybciej]: po zalogowaniu od razu pokaz z przyspieszonym zegarem; kod trybu debugowania jak zawsze
    const qsizetype symulacja = aplikacja.arguments().indexOf("--symulacja");
    if (symulacja > 0 && !zrzut) {
        const int podane = aplikacja.arguments().value(symulacja + 1).toInt();
        const int razy = podane > 1 ? std::min(podane, 1000) : 20;
        QTimer::singleShot(0, &okno, [&okno, &pokaz, razy] {
            if (!okno.trybDebug()) okno.przelaczTrybDebug();
            if (okno.trybDebug()) pokaz->zacznij(razy);
        });
    }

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
