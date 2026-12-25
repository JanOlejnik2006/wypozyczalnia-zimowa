// Testy logiki wypożyczalni na danych z testy/dane/: wycena, wypożyczenie, zwrot w terminie
// i po terminie (symulowany czas), kary za uszkodzenie i zgubienie, rozliczenie kaucji,
// przedłużenie, przeterminowane, zapis zmian do plików.
//
// Ceny z testy/dane/cennik.txt (zł):
//   narty: 60/dzień, kaucja 300, kara 80/dzień spóźnienia, uszkodzenie 400, zgubienie 1500
//   buty:  30/dzień, kaucja 150, kara 40/dzień spóźnienia, uszkodzenie 150, zgubienie 500
//   kask:  15/dzień, kaucja 100, kara 20/dzień spóźnienia, uszkodzenie 100, zgubienie 250

#include <QtTest>

#include <QRegularExpression>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "dane/repozytorium_plikowe.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "model/rodzaje_sprzetu.h"
#include "raporty/raporty.h"

namespace {

const QString NARTY = "6CB3DC42";
const QString BUTY = "A214986A";
const QString KASK = "D0AC75E7";
const QString KASK_W_SERWISIE = "3239C16A";
const QString ANNA = "K000001";

}  // namespace

class TestWypozyczalnia : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<Wypozyczalnia> m_w;

    // Nowa Wypozyczalnia na tych samych plikach – sprawdza, czy zmiany się zapisały
    std::unique_ptr<Wypozyczalnia> wczytajPonownie()
    {
        auto w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QString blad;
        if (!w->wczytaj(&blad)) qWarning() << blad;
        return w;
    }

    // Dopisuje komplety.txt i wczytuje dane od nowa (w testy/dane/ kompletów nie ma)
    void dodajKomplety(const QByteArray& tresc)
    {
        QFile plik(m_folder->filePath("komplety.txt"));
        QVERIFY(plik.open(QIODevice::WriteOnly));
        plik.write(tresc);
        plik.close();
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
    }

    // Treść wszystkich plików danych – do sprawdzenia, że nic się nie zmieniło
    QByteArray trescPlikow() const
    {
        QByteArray wynik;
        const QDir folder(m_folder->path());
        for (const QString& nazwa : folder.entryList(QDir::Files, QDir::Name)) {
            QFile plik(folder.filePath(nazwa));
            if (plik.open(QIODevice::ReadOnly)) wynik += nazwa.toUtf8() + "\n" + plik.readAll();
        }
        return wynik;
    }

    QString wypozyczNartyButyKask(int dni)
    {
        QString id;
        QString blad;
        if (!m_w->wypozycz(ANNA, {NARTY, BUTY, KASK}, dni, &id, &blad)) qWarning() << blad;
        return id;
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        QVERIFY(m_folder->isValid());
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        QVERIFY(m_repozytorium->przygotuj());
        m_zegar = std::make_unique<Zegar>();
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "zakopane");
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
    }

    void cleanup()
    {
        m_w.reset();
        m_zegar.reset();
        m_repozytorium.reset();
        m_folder.reset();
    }

    void wycena()
    {
        const Wypozyczalnia::Wycena wycena = m_w->wycen({NARTY, BUTY, KASK}, 3);
        QCOMPARE(wycena.cena, (60.0 + 30.0 + 15.0) * 3);
        QCOMPARE(wycena.kaucja, 300.0 + 150.0 + 100.0);
        QCOMPARE(wycena.razem, 315.0 + 550.0);
    }

    void wypozyczenie()
    {
        const QString id = wypozyczNartyButyKask(3);
        QCOMPARE(id, QString("ZAKOPANE-000001"));

        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QVERIFY(w);
        QCOMPARE(w->dataOd(), m_zegar->dzis());
        QCOMPARE(w->dataDo(), m_zegar->dzis().addDays(3));
        QCOMPARE(w->sumaCen(), 315.0);
        QCOMPARE(w->kaucja(), 550.0);
        QCOMPARE(m_w->znajdzSprzet(NARTY)->stan(), StanSprzetu::Wypozyczony);
        QCOMPARE(m_w->wypozyczenieSprzetu(KASK), w);

        // Zapisane w plikach
        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->wypozyczenia().size(), std::size_t(1));
        QCOMPARE(ponownie->znajdzSprzet(BUTY)->stan(), StanSprzetu::Wypozyczony);
    }

    void odmowyWypozyczenia()
    {
        QString blad;
        QVERIFY(!m_w->wypozycz(ANNA, {KASK_W_SERWISIE}, 2, nullptr, &blad));
        QVERIFY(blad.contains("w serwisie"));
        QVERIFY(!m_w->wypozycz(ANNA, {"FFFFFFFF"}, 2, nullptr, &blad));
        QVERIFY(blad.contains("nieznany tag"));
        QVERIFY(!m_w->wypozycz(ANNA, {NARTY, NARTY}, 2, nullptr, &blad));
        QVERIFY(!m_w->wypozycz(ANNA, {NARTY}, 0, nullptr, &blad));
        QVERIFY(!m_w->wypozycz(ANNA, {}, 2, nullptr, &blad));
        QVERIFY(!m_w->wypozycz("K999999", {NARTY}, 2, nullptr, &blad));

        // Po nieudanych próbach nic się nie zmieniło
        QVERIFY(m_w->wypozyczenia().empty());
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());

        // Sztuka już wypożyczona
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 2));
        QVERIFY(!m_w->wypozycz("K000002", {NARTY}, 2, nullptr, &blad));
    }

    void zwrotWTerminie()
    {
        wypozyczNartyButyKask(3);
        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY(m_w->zwroc(NARTY, false, &wynik));
        QCOMPARE(wynik.kara, 0.0);
        QVERIFY(!wynik.wszystkoZwrocone);
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());

        QVERIFY(m_w->zwroc(BUTY, false));
        QVERIFY(m_w->zwroc(KASK, false, &wynik));
        QVERIFY(wynik.wszystkoZwrocone);
        QCOMPARE(wynik.rozliczenie, 550.0);   // cała kaucja wraca
        QVERIFY(!m_w->znajdzWypozyczenie(wynik.idWypozyczenia)->otwarte());

        QString blad;
        QVERIFY(!m_w->zwroc(NARTY, false, nullptr, &blad));   // nie jest wypożyczona
    }

    // Symulowany czas: 3 dni wypożyczenia, zwrot po 5 dniach = 2 dni spóźnienia
    void zwrotPoTerminieZUszkodzeniem()
    {
        wypozyczNartyButyKask(3);
        m_zegar->przesun(5);
        QCOMPARE(m_w->przeterminowane().size(), std::size_t(1));
        QVERIFY(m_w->maPrzeterminowane(ANNA));

        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY(m_w->zwroc(NARTY, true, &wynik));
        QCOMPARE(wynik.dniSpoznienia, 2);
        QCOMPARE(wynik.karaSpoznienie, 160.0);
        QCOMPARE(wynik.karaUszkodzenie, 400.0);
        QCOMPARE(wynik.kara, 560.0);
        QCOMPARE(m_w->znajdzSprzet(NARTY)->stan(), StanSprzetu::Uszkodzony);

        QVERIFY(m_w->zwroc(BUTY, false, &wynik));
        QCOMPARE(wynik.kara, 80.0);
        QVERIFY(m_w->zwroc(KASK, false, &wynik));
        QCOMPARE(wynik.kara, 40.0);
        QVERIFY(wynik.wszystkoZwrocone);
        QCOMPARE(wynik.rozliczenie, 550.0 - 680.0);   // kary większe niż kaucja – dopłata 130 zł
        QVERIFY(m_w->przeterminowane().empty());
        QVERIFY(!m_w->maPrzeterminowane(ANNA));

        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->wypozyczenia().front().sumaKar(), 680.0);
    }

    void zgubienie()
    {
        wypozyczNartyButyKask(3);
        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY(m_w->zglosZgubienie(KASK, &wynik));
        QCOMPARE(wynik.kara, 250.0);
        QCOMPARE(m_w->znajdzSprzet(KASK)->stan(), StanSprzetu::Zgubiony);
        QVERIFY(m_w->zglosZgubienie(NARTY, &wynik));
        QVERIFY(m_w->zglosZgubienie(BUTY, &wynik));
        QVERIFY(wynik.wszystkoZwrocone);
        QCOMPARE(wynik.rozliczenie, 550.0 - 250.0 - 1500.0 - 500.0);
    }

    void przedluzenie()
    {
        const QString id = wypozyczNartyButyKask(3);
        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 2, &doplata));
        QCOMPARE(doplata, (60.0 + 30.0 + 15.0) * 2);
        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QCOMPARE(w->liczbaDni(), 5);
        QCOMPARE(w->sumaCen(), 525.0);

        // Po przedłużeniu 5 dni nie jest już spóźnieniem
        m_zegar->przesun(5);
        QVERIFY(m_w->przeterminowane().empty());

        QString blad;
        QVERIFY(!m_w->przedluz(id, 0, nullptr, &blad));
        QVERIFY(!m_w->przedluz("ZAKOPANE-999999", 1, nullptr, &blad));
    }

    void komplety()
    {
        dodajKomplety("Zestaw z kijkami;narty+buty+kask+kijki;15\nZestaw;narty+buty+kask;10\n");
        const double przed = (60.0 + 30.0 + 15.0) * 3;

        const Wypozyczalnia::Wycena wycena = m_w->wycen({KASK, NARTY, BUTY}, 3);   // kolejność skanów bez znaczenia
        QCOMPARE(wycena.komplety, QStringList({"Zestaw"}));
        QCOMPARE(wycena.cena, przed * 0.9);
        QCOMPARE(wycena.rabat, przed * 0.1);
        QCOMPARE(wycena.kaucja, 550.0);              // kaucja bez rabatu
        QCOMPARE(wycena.ceny.value(NARTY), 162.0);

        // Większy komplet jest w pliku pierwszy; dodatkowa sztuka w pełnej cenie
        const QString KIJKI = "9265786A";
        const QString DRUGIE_NARTY = "F2F0D56A";
        const Wypozyczalnia::Wycena wieksza = m_w->wycen({NARTY, BUTY, KASK, KIJKI, DRUGIE_NARTY}, 1);
        QCOMPARE(wieksza.komplety, QStringList({"Zestaw z kijkami"}));
        QCOMPARE(wieksza.cena, 115.0 * 0.85 + 60.0);

        QVERIFY(m_w->wycen({NARTY, BUTY}, 3).komplety.isEmpty());

        // Rabat zostaje w wypożyczeniu i przy przedłużeniu, także gdy część sztuk już wróciła
        const QString id = wypozyczNartyButyKask(3);
        QCOMPARE(m_w->znajdzWypozyczenie(id)->sumaCen(), przed * 0.9);
        QVERIFY(m_w->zwroc(BUTY, false));
        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 1, &doplata));
        QCOMPARE(doplata, (60.0 + 15.0) * 0.9);
    }

    void taryfaGodzinowa()
    {
        QString id;
        QString blad;
        QVERIFY2(m_w->wypozycz(ANNA, {NARTY, KASK}, 2, &id, &blad, "godzinowa"), qPrintable(blad));
        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QCOMPARE(w->taryfa(), QString("godzinowa"));
        QCOMPARE(w->godziny(), 2);
        QCOMPARE(w->poczatek().secsTo(w->termin()), qint64(2 * 3600));
        QCOMPARE(w->sumaCen(), (15.0 + 4.0) * 2);

        // Przedłużenie w godzinach; cena nie przekracza stawki dziennej
        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 1, &doplata));
        QCOMPARE(doplata, 15.0 + 4.0);
        QVERIFY(!m_w->przedluz(id, 22, nullptr, &blad));
        QVERIFY(!m_w->wypozycz(ANNA, {BUTY}, 25, nullptr, &blad, "godzinowa"));
        QVERIFY(!m_w->wypozycz(ANNA, {BUTY}, 1, nullptr, &blad, "nocna"));
        QVERIFY(m_w->znajdzSprzet(BUTY)->dostepny());

        // Zapis i odczyt z pliku
        const auto ponownie = wczytajPonownie();
        const Wypozyczenie* odczytane = ponownie->znajdzWypozyczenie(id);
        QVERIFY(odczytane);
        QCOMPARE(odczytane->godziny(), 3);
        QCOMPARE(odczytane->termin(), m_w->znajdzWypozyczenie(id)->termin());

        // Zwrot w terminie bez dopłaty; dwa dni po terminie – kara za dni, jak w innych taryfach
        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY(m_w->zwroc(KASK, false, &wynik));
        QCOMPARE(wynik.kara, 0.0);
        const int doTerminu = static_cast<int>(m_zegar->dzis().daysTo(m_w->znajdzWypozyczenie(id)->dataDo()));
        m_zegar->przesun(doTerminu + 2);
        QVERIFY(m_w->zwroc(NARTY, false, &wynik));
        QCOMPARE(wynik.kara, 160.0);
    }

    void taryfaTygodniowa()
    {
        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 7, &id, nullptr, "tygodniowa"));
        QCOMPARE(m_w->znajdzWypozyczenie(id)->sumaCen(), 300.0);
        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 2, &doplata));     // dalej w taryfie tygodniowej
        QCOMPARE(doplata, 120.0);
        QCOMPARE(m_w->dostepneStrategie().size(), std::size_t(4));
    }

    // Program sam znajduje najtańszą taryfę na dni – klient z ulicy płaci tyle samo co przez stronę
    void najtanszaTaryfa()
    {
        QCOMPARE(m_w->najtanszaTaryfa({NARTY}, 7), QString("tygodniowa"));   // 300 zł zamiast 400 albo 420
        const int doSoboty = (Qt::Saturday - m_zegar->dzis().dayOfWeek() + 7) % 7;
        m_zegar->przesun(doSoboty);
        QCOMPARE(m_w->najtanszaTaryfa({NARTY}, 1), QString("weekendowa"));
        m_zegar->przesun(doSoboty + 2);                                      // poniedziałek: wszędzie tyle samo
        QCOMPARE(m_w->najtanszaTaryfa({NARTY}, 1), QString("dzienna"));
        QCOMPARE(m_w->najtanszaTaryfa({}, 1), QString("dzienna"));
    }

    // Dopłata za sprzęt sprowadzony z innego oddziału jest w cenie i nie znika przy przedłużeniu
    void doplataZaSprowadzenie()
    {
        QFile oplaty(m_folder->filePath("oplaty.txt"));
        QVERIFY(oplaty.open(QIODevice::WriteOnly));
        oplaty.write("zamowienie_z_innego_oddzialu;50.00\n");
        oplaty.close();
        QFile sprzet(m_folder->filePath("sprzet.txt"));
        QVERIFY(sprzet.open(QIODevice::Append));
        sprzet.write("AABBCCDD;narty;Narty ze Szczyrku 180;dostepny;SZCZYRK;ZAKOPANE;dlugosc=180,din=9\n");
        sprzet.close();
        QVERIFY(m_w->wczytaj());

        QVERIFY(m_w->zInnegoOddzialu("AABBCCDD"));
        QVERIFY(!m_w->zInnegoOddzialu(NARTY));
        QCOMPARE(m_w->wycen({"AABBCCDD", BUTY}, 2).doplata, 0.0);
        const Wypozyczalnia::Wycena wycena = m_w->wycen({"AABBCCDD", BUTY}, 2, "dzienna", nullptr, true);
        QCOMPARE(wycena.doplata, 50.0);                    // tylko za sztukę z innego oddziału
        QCOMPARE(wycena.cena, 180.0 + 50.0);
        QCOMPARE(wycena.razem, 230.0 + 450.0);

        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {"AABBCCDD", BUTY}, 2, &id, nullptr, "dzienna", nullptr, true));
        QCOMPARE(m_w->znajdzWypozyczenie(id)->sumaCen(), 230.0);
        QCOMPARE(m_w->kosztPrzedluzenia(id, 1), 90.0);
        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 1, &doplata));
        QCOMPARE(doplata, 90.0);
        QCOMPARE(m_w->znajdzWypozyczenie(id)->sumaCen(), 320.0);
    }

    // Za małe buty: inna para w tej samej cenie, a komplet i kolejne przedłużenie liczą się dalej
    void wymiana()
    {
        const QString WIEKSZE = "22EED56A";
        dodajKomplety("Zestaw;narty+buty+kask;10\n");
        const QString id = wypozyczNartyButyKask(2);
        const double cena = m_w->znajdzWypozyczenie(id)->sumaCen();

        QString blad;
        QVERIFY(!m_w->wymien(BUTY, "F2F0D56A", false, &blad));      // narty za buty
        QVERIFY(!m_w->wymien(WIEKSZE, BUTY, false, &blad));         // nie jest wypożyczona
        QVERIFY(!m_w->wymien(BUTY, NARTY, false, &blad));           // zajęta
        QCOMPARE(m_w->znajdzSprzet(BUTY)->stan(), StanSprzetu::Wypozyczony);

        QVERIFY2(m_w->wymien(BUTY, WIEKSZE, false, &blad), qPrintable(blad));
        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QCOMPARE(w->sumaCen(), cena);
        QCOMPARE(w->sumaKar(), 0.0);
        QCOMPARE(w->liczbaNiezwroconych(), 3);
        QVERIFY(w->pozycja(BUTY)->wymieniona());
        QVERIFY(m_w->znajdzSprzet(BUTY)->dostepny());
        QCOMPARE(m_w->znajdzSprzet(WIEKSZE)->stan(), StanSprzetu::Wypozyczony);
        QVERIFY(!m_w->wymien(WIEKSZE, BUTY, false, &blad));         // ta para już tu była

        double doplata = 0.0;
        QVERIFY(m_w->przedluz(id, 1, &doplata));
        QCOMPARE(doplata, 105.0 * 0.9);

        // Niesprawna sztuka idzie do serwisu bez opłaty; wszystko wraca z pliku
        QVERIFY(m_w->wymien(NARTY, "F2F0D56A", true, &blad));
        QCOMPARE(m_w->znajdzSprzet(NARTY)->stan(), StanSprzetu::Uszkodzony);
        const auto ponownie = wczytajPonownie();
        const Wypozyczenie* odczytane = ponownie->znajdzWypozyczenie(id);
        QVERIFY(odczytane);
        QCOMPARE(odczytane->pozycje().size(), std::size_t(5));
        QVERIFY(odczytane->pozycja(BUTY)->wymieniona());
        QCOMPARE(odczytane->liczbaNiezwroconych(), 3);
    }

    // Zapowiedź kary jest taka sama jak kara po zwrocie, a obniżona zapisuje się z powodem
    void obnizonaKara()
    {
        const QString id = wypozyczNartyButyKask(1);
        m_zegar->przesun(3);
        QCOMPARE(m_w->kosztZwrotu(NARTY, StanSprzetu::Dostepny).kara, 160.0);
        QCOMPARE(m_w->kosztZwrotu(NARTY, StanSprzetu::Zgubiony).kara, 160.0 + 1500.0);
        QCOMPARE(m_w->kosztZwrotu("FFFFFFFF", StanSprzetu::Dostepny).kara, 0.0);

        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY(m_w->zwroc(BUTY, false, &wynik));
        QCOMPARE(wynik.kara, 80.0);
        QVERIFY(m_w->zwroc(KASK, false, &wynik, nullptr, Wypozyczalnia::Z_CENNIKA, 999.0));   // podnieść się nie da
        QCOMPARE(wynik.kara, 40.0);
        QVERIFY(m_w->zglosZgubienie(NARTY, &wynik, nullptr, 700.0, 0.0, "zamknięta droga; stare narty"));
        QCOMPARE(wynik.karaSpoznienie, 0.0);
        QCOMPARE(wynik.kara, 700.0);
        QCOMPARE(wynik.rozliczenie, 550.0 - 80.0 - 40.0 - 700.0);

        const auto ponownie = wczytajPonownie();
        const Wypozyczenie* w = ponownie->znajdzWypozyczenie(id);
        QVERIFY(w);
        QCOMPARE(w->pozycja(NARTY)->uwagi(), QString("zamknięta droga, stare narty"));   // średnik zepsułby plik
        QVERIFY(w->pozycja(BUTY)->uwagi().isEmpty());
    }

    // Pliki sprzed taryf: cennik z 6 kolumnami, wypożyczenia z 7
    void starePliki()
    {
        QFile cennik(m_folder->filePath("cennik.txt"));
        QVERIFY(cennik.open(QIODevice::WriteOnly));
        cennik.write("narty;60.00;300.00;80.00;400.00;1500.00\nsnowboard;60;300;80;400;1400\n"
                     "buty;30;150;40;150;500\nkask;15;100;20;100;250\nkijki;10;50;15;50;120\n");
        cennik.close();
        QFile wypozyczenia(m_folder->filePath("wypozyczenia.txt"));
        QVERIFY(wypozyczenia.open(QIODevice::WriteOnly));
        wypozyczenia.write("ZAKOPANE-000007;K000001;ZAKOPANE;2026-12-01;2026-12-04;300.00;zamkniete\n");
        wypozyczenia.close();

        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
        QCOMPARE(m_w->znajdzWypozyczenie("ZAKOPANE-000007")->taryfa(), QString("dzienna"));
        QCOMPARE(m_w->znajdzWypozyczenie("ZAKOPANE-000007")->liczbaDni(), 3);
        QCOMPARE(m_w->dostepneStrategie().size(), std::size_t(1));   // sama dzienna
        QVERIFY(!m_w->wypozycz(ANNA, {NARTY}, 2, nullptr, &blad, "godzinowa"));
    }

    void pracownikPrzyWypozyczeniuIZwrocie()
    {
        m_w->ustawPracownika("anna");
        const QString id = wypozyczNartyButyKask(1);
        m_w->ustawPracownika("marek");
        QVERIFY(m_w->zwroc(NARTY, false));

        const auto ponownie = wczytajPonownie();
        const Wypozyczenie* w = ponownie->znajdzWypozyczenie(id);
        QCOMPARE(w->pracownik(), QString("anna"));
        QCOMPARE(w->pozycja(NARTY)->pracownikZwrotu(), QString("marek"));
        QVERIFY(w->pozycja(BUTY)->pracownikZwrotu().isEmpty());
    }

    void raportStanuMagazynu()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        auto obce = std::make_unique<Narty>("AABBCCDD", "Narty z daleka 160");
        QVERIFY(obce->ustawCechy("dlugosc=160,din=6"));
        obce->ustawOddzial("ZAKOPANE");
        obce->ustawLokalizacje("SZCZYRK");
        QVERIFY(m_w->dodajSprzet(std::move(obce)));

        const RaportStanuMagazynu raport;
        QCOMPARE(raport.naglowki().size(), 8);
        const std::vector<Raport::Wiersz> wiersze = raport.wiersze(*m_w);
        QCOMPARE(wiersze.size(), std::size_t(6));                 // 5 typów i RAZEM
        // typ, dostępny, wypożyczony, w transporcie, w serwisie, uszkodzony, zgubiony, razem
        QCOMPARE(wiersze[1].komorki(), QStringList({"kask", "1", "0", "0", "1", "0", "0", "2"}));
        QCOMPARE(wiersze[3].komorki(), QStringList({"narty", "1", "1", "0", "0", "0", "0", "2"}));   // bez tych ze Szczyrku
        QCOMPARE(wiersze.back().komorki(), QStringList({"RAZEM", "9", "1", "0", "1", "0", "0", "11"}));

        const QString podsumowanie = raport.podsumowanie(*m_w).join('\n');
        QVERIFY(podsumowanie.contains("do wypożyczenia: 9"));
        QVERIFY(podsumowanie.contains("Narty z daleka 160 (AABBCCDD) – SZCZYRK"));
    }

    void raportPrzychoduZaOkres()
    {
        QVERIFY(m_w->wypozycz("K000001", {"6CB3DC42"}, 1));
        m_zegar->przesun(10);
        QVERIFY(m_w->wypozycz("K000002", {"A214986A"}, 1));
        RaportPrzychodu raport;
        QCOMPARE(raport.wiersze(*m_w).size(), std::size_t(2));
        QVERIFY(raport.tekst(*m_w).contains("Okres: cały czas"));
        raport.ustawOkres(m_zegar->dzis(), m_zegar->dzis());
        QCOMPARE(raport.wiersze(*m_w).size(), std::size_t(1));
        QVERIFY(raport.podsumowanie(*m_w).contains("Wypożyczeń: 1"));

        QVERIFY(raport.csv(*m_w).startsWith("\xEF\xBB\xBF"));   // bez tego Excel psuje polskie litery
        const QString csv = QString::fromUtf8(raport.csv(*m_w));
        QCOMPARE(csv.count("\r\n"), 2);   // nagłówek i jeden wiersz
        QVERIFY2(csv.contains(QRegularExpression(";\\d+,\\d\\d;0,00;")), qPrintable(csv));   // kwoty z przecinkiem
    }

    // Wypożyczenie na godziny jest spóźnione już tego samego dnia
    void spoznienieWGodzinach()
    {
        Wypozyczenie w("Z-1", "K1", "ZAKOPANE", QDate(2026, 1, 10), QDate(2026, 1, 10), 0);
        w.dodajPozycje(Wypozyczenie::Pozycja("AA", 10));
        w.ustawGodziny(QTime(10, 0), 2);
        const auto o = [](int godzina, int minuta) { return QDateTime(QDate(2026, 1, 10), QTime(godzina, minuta)); };
        QVERIFY(!w.przeterminowane(o(12, 10)));   // kwadrans tolerancji
        QVERIFY(w.przeterminowane(o(12, 30)));
        QCOMPARE(w.opisSpoznienia(o(13, 30)), QString("2 godz."));
        QCOMPARE(w.opisSpoznienia(o(9, 0).addDays(1)), QString("1 dzień"));
    }

    void raportPopularnosci()
    {
        // Narty 2 razy (60 + 120), buty raz z karą za uszkodzenie (30 + 150), kask raz (15)
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY, KASK}, 1));
        QVERIFY(m_w->zwroc(NARTY, false));
        QVERIFY(m_w->zwroc(BUTY, true));
        QVERIFY(m_w->wypozycz("K000002", {NARTY}, 2));

        const RaportPopularnosci raport;
        const std::vector<Raport::Wiersz> wiersze = raport.wiersze(*m_w);
        QCOMPARE(wiersze.size(), m_w->sprzet().size());   // także sztuki ani razu niewypożyczone
        QCOMPARE(wiersze[0].komorki(), QStringList({"1", "Narty allmountain 170", "narty", NARTY, "2", "180.00"}));
        QCOMPARE(wiersze[1].komorki(), QStringList({"2", "Buty narciarskie 42", "buty", BUTY, "1", "180.00"}));
        QCOMPARE(wiersze[2].komorki()[3], KASK);          // tyle samo wypożyczeń, mniejszy przychód
        QCOMPARE(wiersze.back().komorki()[4], QString("0"));

        const QStringList typy = raport.podsumowanie(*m_w);
        QCOMPARE(typy.size(), 6);                         // nagłówek i 5 typów
        QCOMPARE(typy[1], QString("  narty: 2, 180.00 zł"));
        QCOMPARE(typy[2], QString("  buty: 1, 180.00 zł"));
        QVERIFY(raport.tekst(*m_w).contains("NAJPOPULARNIEJSZY SPRZĘT"));
    }

    void sprzetIKlienci()
    {
        QString id;
        QString blad;
        QVERIFY2(m_w->dodajKlienta("Ewa", "Testowa", "+48 600 000 111", &id, &blad), qPrintable(blad));
        QCOMPARE(id, QString("K000006"));
        QVERIFY(!m_w->dodajKlienta("Ewa", "", "", nullptr, &blad));
        QVERIFY(!m_w->dodajKlienta("Ewa", "Testowa", "12ab", nullptr, &blad));
        QCOMPARE(m_w->szukajKlientow("testowa").size(), std::size_t(1));

        std::unique_ptr<Sprzet> nowy = Sprzet::utworz("kijki", "AABBCCDD", "Kijki 110");
        QVERIFY(nowy->ustawCechy("dlugosc=110"));
        QVERIFY2(m_w->dodajSprzet(std::move(nowy), &blad), qPrintable(blad));
        QVERIFY(m_w->znajdzSprzet("aabbccdd"));   // UID bez rozróżniania wielkości liter

        std::unique_ptr<Sprzet> duplikat = Sprzet::utworz("kijki", NARTY, "Kijki");
        QVERIFY(duplikat->ustawCechy("dlugosc=110"));
        QVERIFY(!m_w->dodajSprzet(std::move(duplikat), &blad));

        QVERIFY(m_w->zmienStan(NARTY, StanSprzetu::WSerwisie));
        QVERIFY(!m_w->zmienStan(NARTY, StanSprzetu::Wypozyczony, &blad));   // tylko przez wypożyczenie

        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->klienci().size(), std::size_t(6));
        QCOMPARE(ponownie->sprzet().size(), std::size_t(12));
        QCOMPARE(ponownie->znajdzSprzet(NARTY)->stan(), StanSprzetu::WSerwisie);
    }

    void poprawianieKlienta()
    {
        QString blad;
        QVERIFY2(m_w->zmienKlienta(ANNA, " Anna ", "Nowak;Zielińska", "600 100 201", &blad), qPrintable(blad));
        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->pelneNazwisko(), QString("Anna Nowak Zielińska"));
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->telefon(), QString("600 100 201"));
        QCOMPARE(ponownie->klienci().size(), std::size_t(5));

        QVERIFY(!m_w->zmienKlienta(ANNA, "Anna", "", "600100200", &blad));
        QVERIFY(!m_w->zmienKlienta(ANNA, "Anna", "Nowak", "123", &blad));
        QVERIFY(blad.contains("telefonu"));
        QVERIFY(!m_w->zmienKlienta("K999999", "Anna", "Nowak", "600100200", &blad));
        QCOMPARE(m_w->znajdzKlienta(ANNA)->pelneNazwisko(), QString("Anna Nowak Zielińska"));
    }

    // RODO: na prośbę od razu, chyba że klient coś jeszcze ma albo trzeba trzymać rozliczenia
    void usuwanieKlienta()
    {
        QString blad;
        QVERIFY2(m_w->usunKlienta("K000005", &blad), qPrintable(blad));   // nigdy nic nie wypożyczył
        QVERIFY(!m_w->znajdzKlienta("K000005"));
        QCOMPARE(wczytajPonownie()->klienci().size(), std::size_t(4));

        wypozyczNartyButyKask(2);
        QVERIFY(!m_w->usunKlienta(ANNA, &blad));
        QVERIFY2(blad.contains("niezwrócony"), qPrintable(blad));
        for (const QString& uid : {NARTY, BUTY, KASK}) QVERIFY(m_w->zwroc(uid, false));
        QVERIFY(!m_w->usunKlienta(ANNA, &blad));
        const int rok = m_zegar->dzis().addDays(2).year() + 6;   // termin zwrotu był za dwa dni
        QVERIFY2(blad.contains(QString("do 31.12.%1").arg(rok)), qPrintable(blad));

        // Po tym czasie można; wypożyczenie zostaje, bez danych osobowych
        m_zegar->przesun(int(m_zegar->dzis().daysTo(QDate(rok + 1, 1, 1))));
        QVERIFY2(m_w->usunKlienta(ANNA, &blad), qPrintable(blad));
        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->wypozyczenia().size(), std::size_t(1));
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->pelneNazwisko(), QString("usunięto"));
        QVERIFY(ponownie->znajdzKlienta(ANNA)->telefon().isEmpty());
        QCOMPARE(ponownie->szukajKlientow("").size(), std::size_t(3));    // nie ma go już na listach
    }

    // Po 6 latach od końca roku dane znikają same
    void stareDane()
    {
        const QDate dzis = m_zegar->dzis();
        const int rok = dzis.year();
        const auto zapisz = [this](const QString& nazwa, const QStringList& linie) {
            QFile plik(m_folder->filePath(nazwa));
            return plik.open(QIODevice::WriteOnly) && plik.write(linie.join('\n').toUtf8()) > 0;
        };
        QStringList wypozyczenia{
            QString("Z-1;K000001;ZAKOPANE;%1-02-01;%1-02-05;0;zamkniete").arg(rok - 7),
            QString("Z-2;K000002;ZAKOPANE;%1-12-20;%1-12-30;0;zamkniete").arg(rok - 7),   // oddane po Nowym Roku
            QString("Z-3;K000003;ZAKOPANE;%1-02-01;%1-02-05;0;zamkniete").arg(rok - 8),
            QString("Z-4;K000004;ZAKOPANE;%1-02-01;%1-02-05;0;otwarte").arg(rok - 8),     // nigdy nie wróciło
        };
        QVERIFY(zapisz("pozycje.txt", {QString("Z-2;%1;0;%2-01-02;0").arg(NARTY).arg(rok - 6),
                                       QString("Z-4;%1;0;;0").arg(KASK)}));
        QVERIFY(zapisz("wypozyczenia.txt", wypozyczenia));
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));

        // Same stare wypożyczenia = pewnie zła data w komputerze, więc nic nie znika
        QCOMPARE(m_w->usunStareDane(&blad), 0);

        const QString niedawno = dzis.addDays(-10).toString("yyyy-MM-dd");
        wypozyczenia << QString("Z-5;K000003;ZAKOPANE;%1;%1;0;zamkniete").arg(niedawno);
        QVERIFY(zapisz("wypozyczenia.txt", wypozyczenia));
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
        QCOMPARE(m_w->usunStareDane(&blad), 1);
        const auto ponownie = wczytajPonownie();
        QVERIFY(ponownie->znajdzKlienta(ANNA)->usuniety());
        for (const char* id : {"K000002", "K000003", "K000004", "K000005"}) {
            QVERIFY2(!ponownie->znajdzKlienta(id)->usuniety(), id);
        }
        QCOMPARE(m_w->usunStareDane(&blad), 0);   // drugi raz nie ma już czego
    }

    void wypozyczenieBezSkanu()
    {
        const QString anny = wypozyczNartyButyKask(2);
        QString piotra;
        QVERIFY(m_w->wypozycz("K000002", {"9265786A"}, 1, &piotra));
        const auto szukaj = [this](const QString& fraza) {
            QStringList wynik;
            for (const Wypozyczenie* w : m_w->szukajOtwartych(fraza)) wynik << w->id();
            return wynik;
        };
        QCOMPARE(szukaj("nowak"), QStringList{anny});
        QCOMPARE(szukaj("601 200"), QStringList{piotra});            // fragment telefonu
        QCOMPARE(szukaj(piotra.toLower()), QStringList{piotra});
        QCOMPARE(szukaj("2"), (QStringList{anny, piotra}));          // telefon Anny i numer wypożyczenia Piotra
        QVERIFY(szukaj("zak").isEmpty());                            // nazwa oddziału to nie numer
        QVERIFY(m_w->zwroc("9265786A", false));
        QVERIFY(szukaj("kowalski").isEmpty());                       // zamknięte
    }

    // Sztuka z podanymi danymi, tak jak składa ją okno „Dane sprzętu”
    static std::unique_ptr<Sprzet> sztuka(const QString& typ, const QString& uid, const QString& nazwa, const QString& cechy)
    {
        std::unique_ptr<Sprzet> s = Sprzet::utworz(typ, uid, nazwa);
        s->ustawCechy(cechy);
        return s;
    }

    void poprawianieSprzetu()
    {
        QString blad;
        QVERIFY2(m_w->zmienSprzet(NARTY, sztuka("narty", NARTY, "Narty allmountain 175", "dlugosc=175,din=9"), &blad), qPrintable(blad));
        QVERIFY(m_w->zmienSprzet(KASK_W_SERWISIE, sztuka("buty", KASK_W_SERWISIE, "Buty 38", "rozmiar=38")));   // zły typ
        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->sprzet().size(), std::size_t(11));
        QCOMPARE(ponownie->znajdzSprzet(NARTY)->nazwa(), QString("Narty allmountain 175"));
        QCOMPARE(ponownie->znajdzSprzet(NARTY)->opisCech(), QString("175 cm, DIN 9"));
        QCOMPARE(ponownie->znajdzSprzet(KASK_W_SERWISIE)->typ(), QString("buty"));
        QCOMPARE(ponownie->znajdzSprzet(KASK_W_SERWISIE)->stan(), StanSprzetu::WSerwisie);

        QVERIFY(!m_w->zmienSprzet(NARTY, sztuka("narty", NARTY, " ", "dlugosc=175,din=9"), &blad));
        QVERIFY(!m_w->zmienSprzet("FFFFFFFF", sztuka("narty", "FFFFFFFF", "Narty", "dlugosc=175,din=9"), &blad));
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        QVERIFY(!m_w->zmienSprzet(NARTY, sztuka("narty", NARTY, "Narty", "dlugosc=175,din=9"), &blad));
        QVERIFY2(blad.contains("najpierw zwrot"), qPrintable(blad));
        QCOMPARE(m_w->znajdzSprzet(NARTY)->nazwa(), QString("Narty allmountain 175"));

        // Nieudany zapis (folder zamiast pliku) cofa też wymianę naklejki
        QVERIFY(QFile::remove(m_folder->filePath("sprzet.txt")));
        QVERIFY(QDir().mkpath(m_folder->filePath("sprzet.txt")));
        QVERIFY(!m_w->zmienSprzet(BUTY, sztuka("buty", "AABBCCDD", "Buty 43", "rozmiar=43"), &blad));
        QCOMPARE(m_w->sprzet().size(), std::size_t(11));
        QCOMPARE(m_w->znajdzSprzet(BUTY)->nazwa(), QString("Buty narciarskie 42"));
        QVERIFY(m_w->znajdzSprzet(BUTY)->dostepny());
        QVERIFY(!m_w->znajdzSprzet("AABBCCDD"));
    }

    // Zniszczona naklejka: ta sama sztuka pod nowym numerem, dawne wypożyczenia zostają przy starym
    void nowaNaklejka()
    {
        const QString NOWY = "04AB12CD34EF80";
        QString id;
        QString blad;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1, &id));
        QVERIFY(m_w->zwroc(NARTY, true));
        QVERIFY(!m_w->zmienSprzet(NARTY, sztuka("narty", BUTY, "Narty", "dlugosc=170,din=8"), &blad));
        QVERIFY2(blad.contains("Buty narciarskie 42"), qPrintable(blad));   // ta naklejka jest już na butach

        QVERIFY2(m_w->zmienSprzet(NARTY, sztuka("narty", NOWY, "Narty allmountain 170", "dlugosc=170,din=8"), &blad), qPrintable(blad));
        const auto ponownie = wczytajPonownie();
        const Sprzet* nowa = ponownie->znajdzSprzet(NOWY);
        QVERIFY(nowa);
        QCOMPARE(nowa->stan(), StanSprzetu::Uszkodzony);   // stan i miejsce jak przed wymianą
        QCOMPARE(nowa->lokalizacja(), QString("ZAKOPANE"));
        QCOMPARE(nowa->oddzial(), QString("ZAKOPANE"));
        QVERIFY(!nowa->staraNaklejka());
        QVERIFY(ponownie->znajdzSprzet(NARTY)->staraNaklejka());
        QVERIFY(ponownie->znajdzWypozyczenie(id)->pozycja(NARTY));

        // Stary numer nie liczy się do magazynu
        const RaportStanuMagazynu raport;
        QVERIFY2(raport.podsumowanie(*ponownie).join(' ').contains("w oddziale: 11 szt."), qPrintable(raport.podsumowanie(*ponownie).join(' ')));
        QCOMPARE(raport.wiersze(*ponownie).back().komorki()[6], QString("0"));   // RAZEM, zgubione
        QVERIFY(RaportPopularnosci().tekst(*ponownie).contains("(stara naklejka)"));   // ale był wypożyczany
    }

    // Regulamin: kwota z cennika jest najwyższa, a gdy naprawa kosztuje mniej, oddajemy różnicę
    void tanszaNaprawa()
    {
        QString blad;
        Wypozyczalnia::WynikZwrotu wynik;
        const QString id = wypozyczNartyButyKask(1);
        m_zegar->przesun(3);   // 2 dni po terminie
        QVERIFY(m_w->zwroc(NARTY, true, &wynik, &blad, 250.0));      // cennik: 400
        QCOMPARE(wynik.karaUszkodzenie, 250.0);
        QCOMPARE(wynik.kara, 160.0 + 250.0);
        QVERIFY(m_w->zwroc(BUTY, true, &wynik, &blad, 9999.0));      // więcej niż w cenniku się nie da
        QCOMPARE(wynik.karaUszkodzenie, 150.0);
        QVERIFY(m_w->zwroc(KASK, false, &wynik, &blad, 50.0));       // nieuszkodzony – nic
        QCOMPARE(wynik.karaUszkodzenie, 0.0);
        QCOMPARE(wynik.rozliczenie, 550.0 - (160.0 + 250.0) - (80.0 + 150.0) - 40.0);

        // Po naprawie: opłata za uszkodzenie do oddania, za spóźnienie nie
        const Wypozyczenie* w = nullptr;
        QCOMPARE(m_w->doOddania(NARTY, &w), 250.0);
        QCOMPARE(w->id(), id);
        QCOMPARE(m_w->doOddania(KASK), 0.0);
        QVERIFY(!m_w->oddajRoznice(NARTY, 250.01, &blad));
        QVERIFY2(blad.contains("250.00"), qPrintable(blad));
        QVERIFY(!m_w->oddajRoznice(NARTY, 0.0, &blad));
        QVERIFY2(m_w->oddajRoznice(NARTY, 70.5, &blad), qPrintable(blad));
        QCOMPARE(wczytajPonownie()->znajdzWypozyczenie(id)->pozycja(NARTY)->kara(), 160.0 + 179.5);
        QCOMPARE(m_w->doOddania(NARTY), 179.5);
        QCOMPARE(m_w->znajdzWypozyczenie(id)->pozycja(NARTY)->dataZwrotu(), m_zegar->dzis());

        // Następny klient oddał bez uszkodzeń – z dawnej opłaty nic się już nie oddaje
        QVERIFY(m_w->zmienStan(NARTY, StanSprzetu::Dostepny));
        QVERIFY(m_w->wypozycz("K000002", {NARTY}, 1));
        QCOMPARE(m_w->doOddania(NARTY), 0.0);
        QVERIFY(m_w->zwroc(NARTY, false));
        QCOMPARE(m_w->doOddania(NARTY), 0.0);
    }

    // Uszkodzony plik: nic się nie wczytuje, a żadna operacja nie może nadpisać dobrych plików
    void uszkodzonyPlik()
    {
        const QString id = wypozyczNartyButyKask(2);
        QFile sprzet(m_folder->filePath("sprzet.txt"));
        QVERIFY(sprzet.open(QIODevice::Append));
        sprzet.write("AABBCCDD;kij\n");
        sprzet.close();
        const QByteArray przed = trescPlikow();

        Wypozyczalnia uszkodzona(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QString blad;
        QVERIFY(!uszkodzona.wczytaj(&blad));
        QVERIFY2(blad.startsWith("sprzet.txt, linia "), qPrintable(blad));

        QVERIFY(!uszkodzona.dodajKlienta("Ewa", "Testowa", "+48 600 000 111", nullptr, &blad));
        QVERIFY2(blad.contains("nie zostały wczytane"), qPrintable(blad));
        std::unique_ptr<Sprzet> nowy = Sprzet::utworz("kijki", "AABBCCDD", "Kijki 110");
        QVERIFY(nowy->ustawCechy("dlugosc=110"));
        QVERIFY(!uszkodzona.dodajSprzet(std::move(nowy), &blad));
        QVERIFY2(blad.contains("nie zostały wczytane"), qPrintable(blad));
        Klient zeStrony(QString(), "Ewa", "Testowa", "600000111");
        zeStrony.ustawKonto("11111111-2222-3333-4444-555555555555");
        QVERIFY(!uszkodzona.klientZKonta(zeStrony, nullptr, &blad));
        QVERIFY2(blad.contains("nie zostały wczytane"), qPrintable(blad));
        QVERIFY(!uszkodzona.wypozycz(ANNA, {KASK}, 1));
        QVERIFY(!uszkodzona.przedluz(id, 1));
        QVERIFY(!uszkodzona.zwroc(NARTY, false));
        QVERIFY(!uszkodzona.zmienStan(KASK_W_SERWISIE, StanSprzetu::Dostepny));
        QCOMPARE(trescPlikow(), przed);
    }

    // Program nie może sam zapisać pliku, którego potem nie wczyta
    void zapisaneDaneDajaSieWczytac()
    {
        QString blad;
        QVERIFY(!m_w->dodajKlienta("Ewa", ";", "", nullptr, &blad));   // średnik rozdziela pola w pliku
        QVERIFY2(m_w->dodajKlienta("Ewa", "Nowak;Testowa", "", nullptr, &blad), qPrintable(blad));

        std::unique_ptr<Sprzet> bezNazwy = Sprzet::utworz("kijki", "AABBCCDD", " ; ");
        QVERIFY(bezNazwy->ustawCechy("dlugosc=110"));
        QVERIFY(!m_w->dodajSprzet(std::move(bezNazwy), &blad));

        // Bez oddziału w config.txt nie wiadomo, gdzie leży sprzęt
        Wypozyczalnia bezOddzialu(*m_repozytorium, *m_zegar, "");
        QVERIFY(bezOddzialu.wczytaj());
        std::unique_ptr<Sprzet> kijki = Sprzet::utworz("kijki", "AABBCCDD", "Kijki 110");
        QVERIFY(kijki->ustawCechy("dlugosc=110"));
        QVERIFY(!bezOddzialu.dodajSprzet(std::move(kijki), &blad));
        QVERIFY2(blad.contains("config.txt"), qPrintable(blad));

        const auto ponownie = wczytajPonownie();
        QCOMPARE(ponownie->klienci().size(), std::size_t(6));
        QCOMPARE(ponownie->klienci().back().nazwisko(), QString("Nowak Testowa"));
        QCOMPARE(m_w->klienci().back().nazwisko(), QString("Nowak Testowa"));   // w pamięci to samo co w pliku
    }

    // ------------------------------------------------------------------ ułatwienia przy ladzie

    void cofanie()
    {
        QCOMPARE(m_w->doCofniecia(), QString());
        QString id;
        {
            const Wypozyczalnia::Operacja operacja(*m_w, "wypożyczenie");
            QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 1, &id));
            QVERIFY(m_w->dodajPlatnosc(id, 540.0, FormaPlatnosci::Karta, "wypożyczenie i kaucja"));
        }
        QCOMPARE(m_w->pieniadzeDoCofniecia(), 540.0);

        // Zwrot obu sztuk cofa się w całości: umowa znów otwarta, pieniądze i kary jak przedtem
        m_zegar->przesun(2);
        {
            const Wypozyczalnia::Operacja operacja(*m_w, "zwrot");
            Wypozyczalnia::WynikZwrotu wynik;
            QVERIFY(m_w->zwroc(NARTY, true, nullptr, nullptr, 100.0));
            QVERIFY(m_w->zwroc(BUTY, false, &wynik));
            QVERIFY(m_w->dodajPlatnosc(id, -wynik.rozliczenie, FormaPlatnosci::Gotowka, "rozliczenie kaucji"));
        }
        QVERIFY(!m_w->znajdzWypozyczenie(id)->otwarte());
        QVERIFY(m_w->cofnij());
        QVERIFY(!m_w->cofnij());   // tylko ostatnia operacja
        const auto poZwrocie = wczytajPonownie();
        QVERIFY(poZwrocie->znajdzWypozyczenie(id)->otwarte());
        QCOMPARE(poZwrocie->znajdzWypozyczenie(id)->sumaKar(), 0.0);
        QCOMPARE(poZwrocie->znajdzSprzet(NARTY)->stan(), StanSprzetu::Wypozyczony);
        QCOMPARE(poZwrocie->platnosci().size(), std::size_t(1));
        QCOMPARE(poZwrocie->platnosci().front().forma, FormaPlatnosci::Karta);

        // Przedłużenie wraca do starego terminu
        const QDate termin = m_w->znajdzWypozyczenie(id)->dataDo();
        {
            const Wypozyczalnia::Operacja operacja(*m_w, "przedłużenie");
            QVERIFY(m_w->przedluz(id, 2));
        }
        QVERIFY(m_w->cofnij());
        QCOMPARE(m_w->znajdzWypozyczenie(id)->dataDo(), termin);
    }

    void cofnieteNieLiczySieWRaportach()
    {
        QString id;
        {
            const Wypozyczalnia::Operacja operacja(*m_w, "wypożyczenie");
            QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1, &id));
        }
        QVERIFY(m_w->cofnij());
        const auto ponownie = wczytajPonownie();
        QVERIFY(ponownie->znajdzWypozyczenie(id)->cofniete());
        QVERIFY(ponownie->znajdzSprzet(NARTY)->dostepny());
        QVERIFY(ponownie->otwarte().empty());
        QCOMPARE(RaportPrzychodu().wiersze(*ponownie).size(), std::size_t(0));
        QString nastepne;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1, &nastepne));
        QVERIFY(nastepne != id);   // numer umowy się nie powtarza

        // Sprzęt poszedł już do kogoś innego: nie ma czego cofać
        {
            const Wypozyczalnia::Operacja operacja(*m_w, "zwrot");
            QVERIFY(m_w->zwroc(NARTY, false));
        }
        QVERIFY(m_w->wypozycz("K000002", {NARTY}, 1));
        QString blad;
        QVERIFY(!m_w->cofnij(&blad));
        QVERIFY(blad.contains(nastepne));
    }

    void rabaty()
    {
        const Wypozyczalnia::Wycena wycena = m_w->wycen({NARTY, BUTY}, 1, "dzienna", nullptr, false, {10.0, "znajomy"});
        QCOMPARE(wycena.cena, 81.0);
        QCOMPARE(wycena.rabatDodatkowy, 9.0);
        QCOMPARE(wycena.razem, 81.0 + 450.0);   // kaucja bez rabatu
        QString blad;
        QVERIFY(!m_w->wypozycz(ANNA, {NARTY}, 1, nullptr, &blad, "dzienna", nullptr, false, {10.0, " "}));
        QVERIFY(blad.contains("powód"));
        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1, &id, nullptr, "dzienna", nullptr, false, {10.0, "zna;jomy"}));
        QCOMPARE(wczytajPonownie()->znajdzWypozyczenie(id)->uwagi(), QString("rabat 10%: zna,jomy"));

        // Stały klient: rabat od drugiego zakończonego wypożyczenia
        QFile zasady(m_folder->filePath("zasady.txt"));
        QVERIFY(zasady.open(QIODevice::WriteOnly));
        zasady.write("staly_klient_od;1\nstaly_klient_rabat;5\n");
        zasady.close();
        QVERIFY(m_w->wczytaj());
        QCOMPARE(m_w->rabatStalegoKlienta(ANNA).procent, 0.0);
        QVERIFY(m_w->zwroc(NARTY, false));
        QCOMPARE(m_w->rabatStalegoKlienta(ANNA).procent, 5.0);
        QCOMPARE(m_w->rabatStalegoKlienta("K000002").procent, 0.0);
    }

    void podpowiedzi()
    {
        dodajKomplety("Komplet narciarski;narty+buty+kask;20\n");
        QVERIFY(m_w->podpowiedzKompletu({NARTY}, 1, "dzienna").typ.isEmpty());   // brakuje dwóch rzeczy
        const Wypozyczalnia::Podpowiedz p = m_w->podpowiedzKompletu({NARTY, BUTY}, 1, "dzienna");
        QCOMPARE(p.typ, QString("kask"));
        QCOMPARE(p.rabat, 21.0);           // 20% ze 105 zł
        QCOMPARE(p.doplata, 15.0 - 21.0);  // z kaskiem wychodzi wręcz taniej

        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        QCOMPARE(m_w->podobneWolne(NARTY), QStringList{"Narty slalom 160"});
        QVERIFY(m_w->podobneWolne(KASK_W_SERWISIE).isEmpty());   // kask M to nie „prawie L”
    }

    void grupaIMiary()
    {
        QString id;
        QString blad;
        QVERIFY(!m_w->dodajKlienta("", "SP 5", "", &id, &blad));
        Klient::Dodatki grupa;
        grupa.opiekun = "Jan; Lis";
        QVERIFY2(m_w->dodajKlienta("", "SP 5 Zakopane", "", &id, &blad, grupa), qPrintable(blad));
        Klient::Dodatki miary{178, "43", "6", ""};
        QVERIFY(m_w->zmienKlienta(ANNA, "Anna", "Nowak", "600100200", nullptr, &miary));
        const auto ponownie = wczytajPonownie();
        QVERIFY(ponownie->znajdzKlienta(id)->grupa());
        QCOMPARE(ponownie->znajdzKlienta(id)->dodatki().opiekun, QString("Jan Lis"));
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->opisMiar(), QString("178 cm, but 43, DIN 6"));
    }

    void polaczenieKlientow()
    {
        QString drugi;
        QVERIFY(m_w->dodajKlienta("Ania", "Nowak", "", &drugi, nullptr, {170, "", "", ""}));
        QString id;
        QVERIFY(m_w->wypozycz(drugi, {NARTY}, 1, &id));
        QVERIFY(!m_w->polaczKlientow(ANNA, ANNA));
        QString blad;
        QVERIFY2(m_w->polaczKlientow(ANNA, drugi, &blad), qPrintable(blad));
        const auto ponownie = wczytajPonownie();
        QVERIFY(!ponownie->znajdzKlienta(drugi));
        QCOMPARE(ponownie->znajdzWypozyczenie(id)->idKlienta(), ANNA);
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->imie(), QString("Anna"));
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->dodatki().wzrost, 170);
        QCOMPARE(ponownie->znajdzKlienta(ANNA)->telefon(), QString("600100200"));
    }
};

QTEST_GUILESS_MAIN(TestWypozyczalnia)
#include "test_wypozyczalnia.moc"
