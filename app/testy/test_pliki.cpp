// Testy plików danych (RepozytoriumPlikowe): dane przykładowe, zapis i ponowny odczyt,
// komunikaty o błędach w plikach (z nazwą pliku i numerem linii).
// Każdy test pracuje w osobnym folderze tymczasowym.

#include <QtTest>

#include <QFile>
#include <QTemporaryDir>

#include "dane/repozytorium_plikowe.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "model/rodzaje_sprzetu.h"

class TestPliki : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;

    QString sciezka(const QString& plik) const { return m_folder->filePath(plik); }

    void zapisz(const QString& plik, const QString& tekst)
    {
        QFile f(sciezka(plik));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write(tekst.toUtf8());
    }

    // Repozytorium na pustym folderze tymczasowym (bez kopiowania danych przykładowych)
    RepozytoriumPlikowe puste() const { return RepozytoriumPlikowe(m_folder->path(), "brak"); }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        QVERIFY(m_folder->isValid());
    }

    // Kopia raz na dzień, starsze niż dwa tygodnie znikają, obce foldery zostają
    void codziennaKopia()
    {
        const QDate dzis(2026, 1, 20);
        const RepozytoriumPlikowe repozytorium = puste();
        zapisz("klienci.txt", "rano");
        QVERIFY(repozytorium.zrobKopie(dzis.addDays(-15)));
        QVERIFY(repozytorium.zrobKopie(dzis.addDays(-14)));
        QVERIFY(QDir().mkpath(sciezka("kopie/moje")));
        QVERIFY(repozytorium.zrobKopie(dzis));
        zapisz("klienci.txt", "wieczorem");
        QVERIFY(repozytorium.zrobKopie(dzis));

        QFile kopia(sciezka("kopie/2026-01-20/klienci.txt"));
        QVERIFY(kopia.open(QIODevice::ReadOnly));
        QCOMPARE(kopia.readAll(), QByteArray("rano"));
        QCOMPARE(QDir(sciezka("kopie")).entryList(QDir::Dirs | QDir::NoDotAndDotDot),
                 (QStringList{"2026-01-06", "2026-01-20", "moje"}));
    }

    void danePrzykladowe()
    {
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        QString blad;
        QVERIFY2(repozytorium.przygotuj(&blad), qPrintable(blad));
        QVERIFY(QFile::exists(sciezka("sprzet.txt")));

        Cennik cennik;
        std::vector<std::unique_ptr<Sprzet>> sprzet;
        std::vector<Klient> klienci;
        std::vector<Wypozyczenie> wypozyczenia;
        QVERIFY2(repozytorium.wczytajCennik(cennik, &blad), qPrintable(blad));
        QVERIFY2(repozytorium.wczytajSprzet(sprzet, &blad), qPrintable(blad));
        QVERIFY2(repozytorium.wczytajKlientow(klienci, &blad), qPrintable(blad));
        QVERIFY2(repozytorium.wczytajWypozyczenia(wypozyczenia, &blad), qPrintable(blad));

        QCOMPARE(cennik.typy().size(), 5);
        QVERIFY(cennik.stawka("narty").cenaGodzina > 0);
        QCOMPARE(cennik.komplety().size(), std::size_t(3));
        QCOMPARE(sprzet.size(), std::size_t(27));
        QCOMPARE(klienci.size(), std::size_t(12));
        QCOMPARE(wypozyczenia.size(), std::size_t(10));

        // Każda sztuka ma typ z cennika
        for (const auto& sztuka : sprzet) {
            QVERIFY2(cennik.zawiera(sztuka->typ()), qPrintable(sztuka->uid()));
        }

        // Stan sztuki zgadza się z wypożyczeniami; są wypożyczenia zamknięte, w terminie i po terminie
        QStringList uKlientow;
        int zamkniete = 0, wTerminie = 0, poTerminie = 0;
        for (const Wypozyczenie& w : wypozyczenia) {
            if (!w.otwarte()) ++zamkniete;
            else if (w.przeterminowane(QDate::currentDate())) ++poTerminie;
            else ++wTerminie;
            for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
                QVERIFY2(w.otwarte() || p.zwrocona(), qPrintable(w.id()));
                if (!p.zwrocona()) uKlientow.append(p.uid());
            }
        }
        QCOMPARE(zamkniete, 6);
        QCOMPARE(wTerminie, 2);
        QCOMPARE(poTerminie, 2);
        QCOMPARE(uKlientow.removeDuplicates(), 0);
        for (const auto& sztuka : sprzet) {
            QVERIFY2((sztuka->stan() == StanSprzetu::Wypozyczony) == uKlientow.contains(sztuka->uid()),
                     qPrintable(sztuka->uid()));
        }
    }

    // Kwoty w danych przykładowych są takie, jakie policzyłaby aplikacja
    void kwotyPrzykladowe()
    {
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        Zegar zegar;
        Wypozyczalnia wypozyczalnia(repozytorium, zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(repozytorium.przygotuj(&blad) && wypozyczalnia.wczytaj(&blad), qPrintable(blad));
        for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
            QStringList uidy;
            for (const Wypozyczenie::Pozycja& p : w.pozycje()) uidy.append(p.uid());
            const Wypozyczalnia::Wycena wycena = wypozyczalnia.wycen(uidy, w.okres(), w.taryfa());
            QCOMPARE(w.kaucja(), wycena.kaucja);
            for (const Wypozyczenie::Pozycja& p : w.pozycje()) QCOMPARE(p.cena(), wycena.ceny.value(p.uid()));
        }
    }

    // Dane sprzed tej wersji: jest sprzęt i klienci, nie ma wypożyczeń – przykładowe nie mogą się dokleić
    void przykladoweWypozyczeniaTylkoDoNowychDanych()
    {
        zapisz("sprzet.txt", "6CB3DC42;narty;Narty;dostepny;ZAKOPANE;ZAKOPANE;dlugosc=170,din=8\n");
        zapisz("klienci.txt", "K000009;Jan;Testowy;\n");
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        Zegar zegar;
        Wypozyczalnia wypozyczalnia(repozytorium, zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(repozytorium.przygotuj(&blad) && wypozyczalnia.wczytaj(&blad), qPrintable(blad));
        QVERIFY(wypozyczalnia.wypozyczenia().empty());
        QVERIFY(QFile::exists(sciezka("pracownicy.txt")));
    }

    void pracownicy()
    {
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        QVERIFY(repozytorium.przygotuj());
        std::vector<Pracownik> pracownicy;
        QString blad;
        QVERIFY2(repozytorium.wczytajPracownikow(pracownicy, &blad), qPrintable(blad));
        QCOMPARE(pracownicy.size(), std::size_t(2));
        QCOMPARE(pracownicy[0].pelneNazwisko(), QString("Anna Zawadzka"));
        QVERIFY(pracownicy[0].pinPoprawny("1111"));
        QVERIFY(!pracownicy[0].pinPoprawny("2222"));
        QVERIFY(!pracownicy[0].pinPoprawny(""));
        QVERIFY(pracownicy[1].pinPoprawny("2222"));

        // Bez pracowników nie da się zalogować – to błąd, nie pusta lista
        zapisz("pracownicy.txt", "# login;imie;nazwisko;skrot_pin\n");
        QVERIFY(!repozytorium.wczytajPracownikow(pracownicy, &blad));
        QVERIFY(blad.contains("brak pracowników"));
        zapisz("pracownicy.txt", "anna;Anna;Zawadzka;1111\n");
        QVERIFY(!repozytorium.wczytajPracownikow(pracownicy, &blad));
        QVERIFY(blad.contains("pracownicy.txt, linia 1: niepoprawny skrót"));
        zapisz("pracownicy.txt", "anna;Anna;Zawadzka;;\n");   // jeszcze się nie logowała
        QVERIFY(repozytorium.wczytajPracownikow(pracownicy, &blad));
        QVERIFY(!pracownicy[0].maPin() && !pracownicy[0].pinPoprawny("") && !pracownicy[0].maLatwyPin());
        zapisz("pracownicy.txt", "anna;Anna;Zawadzka;;administrator\n");
        QVERIFY(!repozytorium.wczytajPracownikow(pracownicy, &blad));
        QVERIFY(blad.contains("administrator musi mieć PIN"));
        zapisz("pracownicy.txt", "anna;Anna;Zawadzka;;kierownik\n");
        QVERIFY(!repozytorium.wczytajPracownikow(pracownicy, &blad));
    }

    // przygotuj() nie nadpisuje danych, które już są
    void przygotujNieNadpisuje()
    {
        zapisz("klienci.txt", "K000009;Jan;Testowy;\n");
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        QVERIFY(repozytorium.przygotuj());
        std::vector<Klient> klienci;
        QVERIFY(repozytorium.wczytajKlientow(klienci));
        QCOMPARE(klienci.size(), std::size_t(1));
        QCOMPARE(klienci[0].id(), QString("K000009"));
    }

    void komentarzeIPusteLinie()
    {
        zapisz("klienci.txt", "# id;imie;nazwisko;telefon\n\n  K000001 ; Anna ; Nowak ; 600100200 \n# koniec\n");
        RepozytoriumPlikowe repozytorium = puste();
        std::vector<Klient> klienci;
        QString blad;
        QVERIFY2(repozytorium.wczytajKlientow(klienci, &blad), qPrintable(blad));
        QCOMPARE(klienci.size(), std::size_t(1));
        QCOMPARE(klienci[0].nazwisko(), QString("Nowak"));   // pola przycięte
    }

    void zapisIOdczytSprzetu()
    {
        RepozytoriumPlikowe repozytorium = puste();
        std::vector<std::unique_ptr<Sprzet>> sprzet;
        sprzet.push_back(Sprzet::utworz("narty", "6CB3DC42", "Narty 170"));
        QVERIFY(sprzet.back()->ustawCechy("dlugosc=170,din=8.5"));
        sprzet.back()->ustawStan(StanSprzetu::WSerwisie);
        sprzet.back()->ustawOddzial("ZAKOPANE");
        sprzet.back()->ustawLokalizacje("KRAKOW");
        sprzet.push_back(Sprzet::utworz("kask", "D0AC75E7", "Kask M"));
        QVERIFY(sprzet.back()->ustawCechy("rozmiar=M"));
        sprzet.back()->ustawOddzial("ZAKOPANE");
        sprzet.back()->ustawLokalizacje("ZAKOPANE");

        QString blad;
        QVERIFY2(repozytorium.zapiszSprzet(sprzet, &blad), qPrintable(blad));
        std::vector<std::unique_ptr<Sprzet>> odczytany;
        QVERIFY2(repozytorium.wczytajSprzet(odczytany, &blad), qPrintable(blad));

        QCOMPARE(odczytany.size(), std::size_t(2));
        QVERIFY(dynamic_cast<Narty*>(odczytany[0].get()));   // polimorfizm: właściwa klasa pochodna
        QVERIFY(dynamic_cast<Kask*>(odczytany[1].get()));
        QCOMPARE(odczytany[0]->cechyTekst(), QString("dlugosc=170,din=8.5"));
        QCOMPARE(odczytany[0]->stan(), StanSprzetu::WSerwisie);
        QCOMPARE(odczytany[0]->lokalizacja(), QString("KRAKOW"));
        QCOMPARE(odczytany[1]->nazwa(), QString("Kask M"));
    }

    void zapisIOdczytWypozyczen()
    {
        RepozytoriumPlikowe repozytorium = puste();
        const QDate od(2026, 12, 1);
        Wypozyczenie otwarte("ZAKOPANE-000001", "K000001", "ZAKOPANE", od, od.addDays(3), 400.0);
        otwarte.dodajPozycje({"6CB3DC42", 180.0});
        Wypozyczenie::Pozycja zwrocona("D0AC75E7", 45.0);
        zwrocona.zwroc(od.addDays(5), 40.0);
        otwarte.dodajPozycje(zwrocona);
        Wypozyczenie zamkniete("ZAKOPANE-000002", "K000002", "ZAKOPANE", od, od.addDays(1), 50.0);
        Wypozyczenie::Pozycja kijki("9265786A", 10.0);
        kijki.zwroc(od.addDays(1), 0.0);
        zamkniete.dodajPozycje(kijki);
        zamkniete.zamknij();

        QString blad;
        QVERIFY2(repozytorium.zapiszWypozyczenia({otwarte, zamkniete}, &blad), qPrintable(blad));
        std::vector<Wypozyczenie> odczytane;
        QVERIFY2(repozytorium.wczytajWypozyczenia(odczytane, &blad), qPrintable(blad));

        QCOMPARE(odczytane.size(), std::size_t(2));
        const Wypozyczenie& w = odczytane[0];
        QCOMPARE(w.id(), QString("ZAKOPANE-000001"));
        QCOMPARE(w.dataDo(), od.addDays(3));
        QCOMPARE(w.kaucja(), 400.0);
        QVERIFY(w.otwarte());
        QCOMPARE(w.pozycje().size(), std::size_t(2));
        QVERIFY(!w.pozycja("6CB3DC42")->zwrocona());
        QCOMPARE(w.pozycja("D0AC75E7")->dataZwrotu(), od.addDays(5));
        QCOMPARE(w.pozycja("D0AC75E7")->kara(), 40.0);
        QCOMPARE(w.sumaCen(), 225.0);
        QVERIFY(!odczytane[1].otwarte());
    }

    void zapisIOdczytKlientow()
    {
        RepozytoriumPlikowe repozytorium = puste();
        // ';' w polu nie może rozbić rekordu
        QVERIFY(repozytorium.zapiszKlientow({Klient("K000001", "Anna", "Nowak;Kowalska", "600100200")}));
        std::vector<Klient> klienci;
        QString blad;
        QVERIFY2(repozytorium.wczytajKlientow(klienci, &blad), qPrintable(blad));
        QCOMPARE(klienci.size(), std::size_t(1));
        QCOMPARE(klienci[0].telefon(), QString("600100200"));
    }

    void oddzialy()
    {
        RepozytoriumPlikowe przyklad(m_folder->path(), DANE_PRZYKLADOWE);
        std::vector<Oddzial> oddzialy;
        QString blad;
        QVERIFY2(przyklad.przygotuj(&blad) && przyklad.wczytajOddzialy(oddzialy, &blad), qPrintable(blad));
        QCOMPARE(oddzialy.size(), std::size_t(3));
        for (const Oddzial& o : oddzialy) QVERIFY2(o.maPolozenie() && o.maGodziny(), qPrintable(o.id()));

        zapisz("oddzialy.txt", "zakopane;18 000 00 01;49.2968;19.9488;pn-śr 8:00-18:00,  sb 09:30-14:00, 24.12 8:00-14:00, 25.12 zamknięte, 27.03.2027 8:00-12:00\n"
                                "SZCZYRK;;;;\n");
        QVERIFY2(przyklad.wczytajOddzialy(oddzialy, &blad), qPrintable(blad));
        QCOMPARE(oddzialy.size(), std::size_t(2));
        QCOMPARE(oddzialy[0].id(), QString("ZAKOPANE"));
        QCOMPARE(oddzialy[0].szerokosc(), 49.2968);
        QCOMPARE(oddzialy[0].dlugosc(), 19.9488);
        QCOMPARE(oddzialy[0].godziny(3).otwarcie, QTime(8, 0));
        QCOMPARE(oddzialy[0].godziny(3).zamkniecie, QTime(18, 0));
        QVERIFY(!oddzialy[0].godziny(4).otwarte());
        QCOMPARE(oddzialy[0].godziny(6).otwarcie, QTime(9, 30));
        QVERIFY(!oddzialy[0].godziny(7).otwarte());
        // Święta: co rok albo tylko w podanym roku, w pozostałe dni godziny z tygodnia
        QCOMPARE(oddzialy[0].godziny(QDate(2026, 12, 23)).zamkniecie, QTime(18, 0));   // środa
        QCOMPARE(oddzialy[0].godziny(QDate(2026, 12, 24)).zamkniecie, QTime(14, 0));
        QVERIFY(!oddzialy[0].godziny(QDate(2028, 12, 25)).otwarte());                  // poniedziałek
        QCOMPARE(oddzialy[0].godziny(QDate(2027, 3, 27)).zamkniecie, QTime(12, 0));
        QCOMPARE(oddzialy[0].godziny(QDate(2028, 3, 27)).zamkniecie, QTime(18, 0));
        QVERIFY(!oddzialy[1].maPolozenie() && !oddzialy[1].maGodziny());   // sama nazwa też wystarczy
    }

    void bledyKompletow()
    {
        const std::pair<QString, QString> przypadki[] = {
            {"Zestaw;narty+sanki;10\n", "brak typu „sanki” w cenniku"},
            {"Zestaw;narty;10\n", "co najmniej dwa typy"},
            {"Zestaw;narty+narty;10\n", "występuje drugi raz"},
            {"Zestaw;narty+kask;120\n", "niepoprawny rabat „120”"},
        };
        for (const auto& [tresc, oczekiwany] : przypadki) {
            zapisz("cennik.txt", "narty;60;300;80;400;1500\nkask;15;100;20;100;250\n");
            zapisz("komplety.txt", tresc);
            RepozytoriumPlikowe repozytorium = puste();
            Cennik cennik;
            QString blad;
            QVERIFY(!repozytorium.wczytajCennik(cennik, &blad));
            QVERIFY2(blad.contains("komplety.txt, linia 1") && blad.contains(oczekiwany), qPrintable(blad));
        }
    }

    // Błąd w pliku: false i opis z nazwą pliku, numerem linii i przyczyną
    void bledy_data()
    {
        QTest::addColumn<QString>("plik");
        QTest::addColumn<QString>("tresc");
        QTest::addColumn<QString>("oczekiwany");

        const QString cennikNarty = "narty;60.00;300.00;80.00;400.00;1500.00\n";
        QTest::newRow("cennik: typ drugi raz") << "cennik.txt" << cennikNarty + cennikNarty
                                               << "cennik.txt, linia 2: typ „narty” występuje drugi raz";
        QTest::newRow("cennik: zła kwota") << "cennik.txt" << "narty;6O.00;300.00;80.00;400.00;1500.00\n"
                                           << "cennik.txt, linia 1: niepoprawna kwota „6O.00”";
        QTest::newRow("cennik: za mało pól") << "cennik.txt" << "narty;60.00\n" << "cennik.txt, linia 1:";
        QTest::newRow("cennik: zła stawka tygodniowa") << "cennik.txt"
                                                       << "narty;60;300;80;400;1500;15;50;tydzień\n"
                                                       << "cennik.txt, linia 1: niepoprawna kwota „tydzień”";
        QTest::newRow("cennik: pusty") << "cennik.txt" << "# typ;cena\n" << "brak cennika";

        const QString narty = "6CB3DC42;narty;Narty;dostepny;ZAKOPANE;ZAKOPANE;dlugosc=170,din=8\n";
        QTest::newRow("sprzęt: zły UID") << "sprzet.txt"
                                         << "XYZ;narty;Narty;dostepny;ZAKOPANE;ZAKOPANE;dlugosc=170,din=8\n"
                                         << "sprzet.txt, linia 1: niepoprawny UID „XYZ”";
        QTest::newRow("sprzęt: UID drugi raz") << "sprzet.txt" << narty + narty
                                               << "sprzet.txt, linia 2: UID 6CB3DC42 występuje drugi raz";
        QTest::newRow("sprzęt: nieznany typ") << "sprzet.txt"
                                              << "6CB3DC42;sanki;Sanki;dostepny;ZAKOPANE;ZAKOPANE;x=1\n"
                                              << "nieznany typ sprzętu „sanki”";
        QTest::newRow("sprzęt: nieznany stan") << "sprzet.txt"
                                               << "6CB3DC42;narty;Narty;zepsuty;ZAKOPANE;ZAKOPANE;dlugosc=170,din=8\n"
                                               << "nieznany stan „zepsuty”";
        QTest::newRow("sprzęt: złe cechy") << "sprzet.txt"
                                           << "6CB3DC42;narty;Narty;dostepny;ZAKOPANE;ZAKOPANE;dlugosc=170\n"
                                           << "sprzet.txt, linia 1:";

        QTest::newRow("oddziały: zła godzina") << "oddzialy.txt" << "ZAKOPANE;;;;pn-pt 8:00-25:00\n"
                                               << "oddzialy.txt, linia 1: niepoprawne godziny „pn-pt 8:00-25:00”";
        QTest::newRow("oddziały: zamknięcie przed otwarciem") << "oddzialy.txt" << "ZAKOPANE;;;;pn 18:00-8:00\n"
                                                              << "niepoprawne godziny";
        QTest::newRow("oddziały: nieznany dzień") << "oddzialy.txt" << "ZAKOPANE;;;;pn-xx 8:00-18:00\n"
                                                  << "niepoprawne godziny";
        QTest::newRow("oddziały: nie ma takiego dnia") << "oddzialy.txt" << "ZAKOPANE;;;;pn 8:00-18:00, 31.11 zamkniete\n"
                                                       << "niepoprawne godziny";
        QTest::newRow("oddziały: święto bez godzin") << "oddzialy.txt" << "ZAKOPANE;;;;pn 8:00-18:00, 25.12\n"
                                                     << "niepoprawne godziny";
        QTest::newRow("oddziały: złe położenie") << "oddzialy.txt" << "ZAKOPANE;;49,29;19.94;\n"
                                                 << "oddzialy.txt, linia 1: niepoprawne położenie „49,29;19.94”";
        QTest::newRow("oddziały: drugi raz") << "oddzialy.txt" << "ZAKOPANE;;;;\nzakopane;;;;\n"
                                             << "oddzialy.txt, linia 2: oddział „ZAKOPANE” występuje drugi raz";

        QTest::newRow("klienci: id drugi raz") << "klienci.txt" << "K000001;Anna;Nowak;\nK000001;Jan;Nowak;\n"
                                               << "klienci.txt, linia 2: klient „K000001” występuje drugi raz";
        QTest::newRow("klienci: brak nazwiska") << "klienci.txt" << "K000001;Anna;;\n" << "brak nazwiska";

        QTest::newRow("wypożyczenia: zła data") << "wypozyczenia.txt"
                                                << "Z-1;K000001;ZAKOPANE;2026-13-01;2026-12-04;100.00;otwarte\n"
                                                << "niepoprawna data od „2026-13-01”";
        QTest::newRow("wypożyczenia: do przed od") << "wypozyczenia.txt"
                                                   << "Z-1;K000001;ZAKOPANE;2026-12-05;2026-12-04;100.00;otwarte\n"
                                                   << "data do jest wcześniejsza niż data od";
        QTest::newRow("wypożyczenia: godziny bez godziny od") << "wypozyczenia.txt"
            << "Z-1;K000001;ZAKOPANE;2026-12-01;2026-12-01;100.00;otwarte;godzinowa;;2\n"
            << "niepoprawna godzina od";
        QTest::newRow("wypożyczenia: zła liczba godzin") << "wypozyczenia.txt"
            << "Z-1;K000001;ZAKOPANE;2026-12-01;2026-12-01;100.00;otwarte;godzinowa;10:00;dwie\n"
            << "niepoprawna liczba godzin „dwie”";
        QTest::newRow("pozycje: nieznane wypożyczenie") << "pozycje.txt" << "Z-9;6CB3DC42;60.00;;0.00\n"
                                                        << "pozycje.txt, linia 1: nieznane wypożyczenie „Z-9”";
    }

    void bledy()
    {
        QFETCH(QString, plik);
        QFETCH(QString, tresc);
        QFETCH(QString, oczekiwany);
        zapisz(plik, tresc);

        RepozytoriumPlikowe repozytorium = puste();
        QString blad;
        bool ok = true;
        if (plik == "cennik.txt") {
            Cennik cennik;
            ok = repozytorium.wczytajCennik(cennik, &blad);
        } else if (plik == "sprzet.txt") {
            std::vector<std::unique_ptr<Sprzet>> sprzet;
            ok = repozytorium.wczytajSprzet(sprzet, &blad);
        } else if (plik == "oddzialy.txt") {
            std::vector<Oddzial> oddzialy;
            ok = repozytorium.wczytajOddzialy(oddzialy, &blad);
        } else if (plik == "klienci.txt") {
            std::vector<Klient> klienci;
            ok = repozytorium.wczytajKlientow(klienci, &blad);
        } else {
            std::vector<Wypozyczenie> wypozyczenia;
            ok = repozytorium.wczytajWypozyczenia(wypozyczenia, &blad);
        }
        QVERIFY(!ok);
        QVERIFY2(blad.contains(oczekiwany), qPrintable("jest: " + blad));
    }
};

QTEST_GUILESS_MAIN(TestPliki)
#include "test_pliki.moc"
