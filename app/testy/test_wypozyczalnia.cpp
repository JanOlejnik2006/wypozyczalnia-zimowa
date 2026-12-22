// Testy logiki wypożyczalni na danych przykładowych: wycena, wypożyczenie, zwrot w terminie
// i po terminie (symulowany czas), kary za uszkodzenie i zgubienie, rozliczenie kaucji,
// przedłużenie, przeterminowane, zapis zmian do plików.
//
// Ceny z dane_przykladowe/cennik.txt (zł):
//   narty: 60/dzień, kaucja 300, kara 80/dzień spóźnienia, uszkodzenie 400, zgubienie 1500
//   buty:  30/dzień, kaucja 150, kara 40/dzień spóźnienia, uszkodzenie 150, zgubienie 500
//   kask:  15/dzień, kaucja 100, kara 20/dzień spóźnienia, uszkodzenie 100, zgubienie 250

#include <QtTest>

#include <QTemporaryDir>

#include "dane/repozytorium_plikowe.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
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
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_PRZYKLADOWE);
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
};

QTEST_GUILESS_MAIN(TestWypozyczalnia)
#include "test_wypozyczalnia.moc"
