// Testy modelu: cennik, liczenie cen i kar (wszystkie taryfy), rodzaje sprzętu i ich cechy,
// stany sprzętu, wypożyczenie z pozycjami, wyszukiwanie klientów.

#include <QtTest>

#include "logika/strategia_ceny.h"
#include "model/cennik.h"
#include "model/klient.h"
#include "model/rodzaje_sprzetu.h"
#include "model/wypozyczenie.h"

class TestCeny : public QObject {
    Q_OBJECT

private:
    Cennik m_cennik;

private slots:
    void initTestCase()
    {
        m_cennik.ustaw("narty", {60.0, 300.0, 80.0, 400.0, 1500.0, 15.0, 50.0, 300.0});
        m_cennik.ustaw("kask", {15.0, 100.0, 20.0, 100.0, 250.0});
    }

    void cennik()
    {
        QVERIFY(m_cennik.zawiera("narty"));
        QVERIFY(!m_cennik.zawiera("sanki"));
        QCOMPARE(m_cennik.stawka("narty").cenaDzien, 60.0);
        QCOMPARE(m_cennik.stawka("sanki").cenaDzien, 0.0);   // nieznany typ – same zera
        QCOMPARE(m_cennik.typy(), QStringList({"kask", "narty"}));
        QVERIFY(Cennik().pusty());
    }

    // Polimorfizm: strategia liczy przez Sprzet&, nie wiedząc, jaki to rodzaj
    void cenaDzienna_data()
    {
        QTest::addColumn<QString>("typ");
        QTest::addColumn<int>("dni");
        QTest::addColumn<double>("cena");
        QTest::newRow("narty 1 dzień") << "narty" << 1 << 60.0;
        QTest::newRow("narty 3 dni") << "narty" << 3 << 180.0;
        QTest::newRow("kask 7 dni") << "kask" << 7 << 105.0;
        QTest::newRow("0 dni = jak 1") << "narty" << 0 << 60.0;
    }

    void cenaDzienna()
    {
        QFETCH(QString, typ);
        QFETCH(int, dni);
        QFETCH(double, cena);
        const std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, "AABBCCDD", "test");
        const CenaDzienna strategia(m_cennik);
        QCOMPARE(strategia.cena(*sztuka, {QDate(2026, 12, 21), dni}), cena);
    }

    // Kask nie ma w tym teście stawek innych taryf – wszędzie liczy się jak dzienna
    void inneTaryfy_data()
    {
        QTest::addColumn<QString>("taryfa");
        QTest::addColumn<QString>("typ");
        QTest::addColumn<QDate>("od");
        QTest::addColumn<int>("ile");
        QTest::addColumn<double>("cena");
        const QDate poniedzialek(2026, 12, 21);
        const QDate piatek(2026, 12, 25);
        QTest::newRow("2 godziny") << "godzinowa" << "narty" << poniedzialek << 2 << 30.0;
        QTest::newRow("6 godzin = najwyżej dzień") << "godzinowa" << "narty" << poniedzialek << 6 << 60.0;
        QTest::newRow("godziny bez stawki") << "godzinowa" << "kask" << poniedzialek << 2 << 15.0;
        QTest::newRow("pt-nd") << "weekendowa" << "narty" << piatek << 3 << 160.0;
        QTest::newRow("pn-pt") << "weekendowa" << "narty" << poniedzialek << 5 << 300.0;
        QTest::newRow("cały tydzień z weekendem") << "weekendowa" << "narty" << poniedzialek << 7 << 400.0;
        QTest::newRow("weekend bez stawki") << "weekendowa" << "kask" << piatek << 3 << 45.0;
        QTest::newRow("3 dni") << "tygodniowa" << "narty" << poniedzialek << 3 << 180.0;
        QTest::newRow("6 dni = najwyżej tydzień") << "tygodniowa" << "narty" << poniedzialek << 6 << 300.0;
        QTest::newRow("7 dni") << "tygodniowa" << "narty" << poniedzialek << 7 << 300.0;
        QTest::newRow("10 dni") << "tygodniowa" << "narty" << poniedzialek << 10 << 480.0;
        QTest::newRow("tydzień bez stawki") << "tygodniowa" << "kask" << poniedzialek << 7 << 105.0;
    }

    void inneTaryfy()
    {
        QFETCH(QString, taryfa);
        QFETCH(QString, typ);
        QFETCH(QDate, od);
        QFETCH(int, ile);
        QFETCH(double, cena);
        std::vector<std::unique_ptr<StrategiaCeny>> strategie;
        strategie.push_back(std::make_unique<CenaGodzinowa>(m_cennik));
        strategie.push_back(std::make_unique<CenaWeekendowa>(m_cennik));
        strategie.push_back(std::make_unique<CenaTygodniowa>(m_cennik));
        const std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, "AABBCCDD", "test");
        bool znaleziona = false;
        for (const auto& strategia : strategie) {
            QVERIFY(strategia->dostepna());
            QCOMPARE(strategia->karaZaSpoznienie(*sztuka, 1), typ == "narty" ? 80.0 : 20.0);
            if (strategia->klucz() != taryfa) continue;
            znaleziona = true;
            QCOMPARE(strategia->cena(*sztuka, {od, ile}), cena);
        }
        QVERIFY(znaleziona);
    }

    void doplataZaGodziny()
    {
        const Narty narty("AABBCCDD", "Narty");
        const CenaGodzinowa godzinowa(m_cennik);
        QCOMPARE(godzinowa.doplataZaGodziny(narty, 0), 0.0);
        QCOMPARE(godzinowa.doplataZaGodziny(narty, 2), 30.0);
        QCOMPARE(godzinowa.doplataZaGodziny(narty, 9), 80.0);   // najwyżej kara za dzień
        QCOMPARE(CenaDzienna(m_cennik).doplataZaGodziny(narty, 2), 0.0);

        Wypozyczenie w("ZAKOPANE-000001", "K000001", "ZAKOPANE", QDate(2026, 12, 21), QDate(2026, 12, 21), 300.0);
        w.ustawGodziny(QTime(10, 0), 2);
        const auto o = [](int godzina, int minuta) { return QDateTime(QDate(2026, 12, 21), QTime(godzina, minuta)); };
        QCOMPARE(w.termin(), o(12, 0));
        QCOMPARE(w.opisTerminu(), QString("21.12.2026 12:00"));
        QCOMPARE(w.godzinySpoznienia(o(11, 0)), 0);
        QCOMPARE(w.godzinySpoznienia(o(12, 15)), 0);            // 15 minut tolerancji
        QCOMPARE(w.godzinySpoznienia(o(12, 16)), 1);
        QCOMPARE(w.godzinySpoznienia(o(14, 1)), 3);
        QCOMPARE(w.godzinySpoznienia(o(12, 0).addDays(1)), 0);  // od jutra liczą się dni
        QCOMPARE(w.dniSpoznienia(QDate(2026, 12, 22)), 1);

        w.ustawGodziny(QTime(23, 0), 2);                        // termin po północy
        QCOMPARE(w.dataDo(), QDate(2026, 12, 22));
        QCOMPARE(w.dniSpoznienia(QDate(2026, 12, 22)), 0);
    }

    void kary()
    {
        const Narty narty("AABBCCDD", "Narty");
        const CenaDzienna strategia(m_cennik);
        QCOMPARE(strategia.karaZaSpoznienie(narty, 0), 0.0);
        QCOMPARE(strategia.karaZaSpoznienie(narty, 2), 160.0);
        QCOMPARE(strategia.karaZaSpoznienie(narty, -3), 0.0);
        QCOMPARE(strategia.kaucja(narty), 300.0);
        QCOMPARE(strategia.karaZaUszkodzenie(narty), 400.0);
        QCOMPARE(strategia.karaZaZgubienie(narty), 1500.0);
    }

    // Fabryka tworzy właściwą klasę pochodną
    void fabrykaSprzetu()
    {
        for (const QString& typ : {"narty", "snowboard", "buty", "kask", "kijki"}) {
            const std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, "AABBCCDD", "test");
            QVERIFY2(sztuka, qPrintable(typ));
            QCOMPARE(sztuka->typ(), typ);
        }
        QVERIFY(Sprzet::utworz("NARTY", "AABBCCDD", "x"));   // wielkość liter bez znaczenia
        QVERIFY(!Sprzet::utworz("sanki", "AABBCCDD", "x"));
    }

    // Każdy rodzaj sam odczytuje i zapisuje swoje cechy
    void cechy_data()
    {
        QTest::addColumn<QString>("typ");
        QTest::addColumn<QString>("tekst");
        QTest::addColumn<bool>("poprawne");
        QTest::addColumn<QString>("opis");
        QTest::newRow("narty") << "narty" << "dlugosc=170,din=8" << true << "170 cm, DIN 8";
        QTest::newRow("narty bez din") << "narty" << "dlugosc=170" << false << "";
        QTest::newRow("narty za długie") << "narty" << "dlugosc=400,din=8" << false << "";
        QTest::newRow("snowboard") << "snowboard" << "dlugosc=155" << true << "155 cm";
        QTest::newRow("buty") << "buty" << "rozmiar=42" << true << "rozmiar 42";
        QTest::newRow("buty litery") << "buty" << "rozmiar=duze" << false << "";
        QTest::newRow("kask") << "kask" << "rozmiar=m" << true << "rozmiar M";
        QTest::newRow("kask zły rozmiar") << "kask" << "rozmiar=Q" << false << "";
        QTest::newRow("kijki") << "kijki" << "dlugosc=120" << true << "120 cm";
        QTest::newRow("zły format") << "kijki" << "120" << false << "";
        QTest::newRow("puste") << "snowboard" << "" << false << "";
    }

    void cechy()
    {
        QFETCH(QString, typ);
        QFETCH(QString, tekst);
        QFETCH(bool, poprawne);
        QFETCH(QString, opis);
        const std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, "AABBCCDD", "test");
        QCOMPARE(sztuka->ustawCechy(tekst), poprawne);
        if (!poprawne) return;
        QCOMPARE(sztuka->opisCech(), opis);

        // Zapis i ponowny odczyt daje to samo
        const std::unique_ptr<Sprzet> kopia = Sprzet::utworz(typ, "AABBCCDD", "test");
        QVERIFY(kopia->ustawCechy(sztuka->cechyTekst()));
        QCOMPARE(kopia->cechyTekst(), sztuka->cechyTekst());
    }

    void stanySprzetu()
    {
        for (StanSprzetu stan : {StanSprzetu::Dostepny, StanSprzetu::Wypozyczony, StanSprzetu::WTransporcie,
                                 StanSprzetu::WSerwisie, StanSprzetu::Uszkodzony, StanSprzetu::Zgubiony}) {
            StanSprzetu odczytany = StanSprzetu::Dostepny;
            QVERIFY(stanZTekstu(stanNaTekst(stan), odczytany));
            QCOMPARE(odczytany, stan);
        }
        StanSprzetu stan;
        QVERIFY(!stanZTekstu("zepsuty", stan));
    }

    void wypozyczenie()
    {
        const QDate od(2026, 12, 1);
        Wypozyczenie w("ZAKOPANE-000001", "K000001", "ZAKOPANE", od, od.addDays(3), 400.0);
        w.dodajPozycje({"AAAA0001", 180.0});
        w.dodajPozycje({"AAAA0002", 45.0});
        QCOMPARE(w.liczbaDni(), 3);
        QCOMPARE(w.sumaCen(), 225.0);
        QCOMPARE(w.liczbaNiezwroconych(), 2);

        // W terminie i po terminie
        QVERIFY(!w.przeterminowane(od.addDays(3)));
        QVERIFY(w.przeterminowane(od.addDays(5)));
        QCOMPARE(w.dniSpoznienia(od.addDays(5)), 2);
        QCOMPARE(w.dniSpoznienia(od.addDays(1)), 0);

        // Zwrot częściowy, potem całość
        w.pozycja("AAAA0001")->zwroc(od.addDays(5), 160.0);
        QCOMPARE(w.liczbaNiezwroconych(), 1);
        QVERIFY(!w.wszystkoZwrocone());
        QVERIFY(w.przeterminowane(od.addDays(5)));
        w.pozycja("AAAA0002")->zwroc(od.addDays(5), 40.0);
        QVERIFY(w.wszystkoZwrocone());
        QVERIFY(!w.przeterminowane(od.addDays(5)));   // wszystko oddane – już nie przeterminowane
        QCOMPARE(w.sumaKar(), 200.0);
        QVERIFY(!w.pozycja("FFFF0000"));

        w.zamknij();
        QVERIFY(!w.otwarte());
    }

    void szukanieKlienta()
    {
        const Klient klient("K000001", "Anna", "Nowak", "600 100 200");
        QVERIFY(klient.pasuje("nowak"));
        QVERIFY(klient.pasuje("NOW"));
        QVERIFY(klient.pasuje("100200"));
        QVERIFY(klient.pasuje("600-100"));
        QVERIFY(klient.pasuje(""));
        QVERIFY(!klient.pasuje("Kowalski"));
        QVERIFY(!klient.pasuje("999"));
        QCOMPARE(klient.pelneNazwisko(), QString("Anna Nowak"));
    }
};

QTEST_GUILESS_MAIN(TestCeny)
#include "test_ceny.moc"
