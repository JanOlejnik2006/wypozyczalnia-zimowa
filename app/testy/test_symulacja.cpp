// Testy symulacji ruchu: wymyślony magazyn i historia, zdarzenia na żywo, bezpieczeństwo prawdziwych danych,
// włączanie i kończenie pokazu w oknie (Qt „offscreen”).

#include <QtTest>

#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QTableWidget>
#include <QTemporaryDir>

#include "czytnik/czytnik.h"
#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "gui/ekran_sprzet.h"
#include "gui/ekran_zwrot.h"
#include "gui/okno_glowne.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "symulacja/dane_pokazu.h"
#include "symulacja/pokaz.h"
#include "symulacja/repozytorium_pokazu.h"
#include "symulacja/symulacja_ruchu.h"

namespace {

const QStringList ZALOGA = {"anna", "marek"};
const QString NARTY = "6CB3DC42";   // prawdziwa sztuka, dostępna w danych testowych

}  // namespace

class TestSymulacja : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_pliki;
    std::unique_ptr<RepozytoriumPokazu> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<Wypozyczalnia> m_w;

    // Same dane pokazu, bez okna
    std::shared_ptr<DanePokazu> zacznij(quint32 ziarno)
    {
        const auto dane = std::make_shared<DanePokazu>(*m_w, ZALOGA, ziarno);
        m_repozytorium->zacznij(dane);
        QString blad;
        if (!m_w->wczytaj(&blad)) qWarning("%s", qPrintable(blad));
        return dane;
    }

    // Nazwa pliku → treść
    QMap<QString, QByteArray> pliki() const
    {
        QMap<QString, QByteArray> wynik;
        for (const QString& nazwa : QDir(m_folder->path()).entryList(QDir::Files)) {
            QFile plik(m_folder->filePath(nazwa));
            if (plik.open(QIODevice::ReadOnly)) wynik.insert(nazwa, plik.readAll());
        }
        return wynik;
    }

    // Sztuka jest „wypożyczona” dokładnie wtedy, gdy ma ją jedno otwarte wypożyczenie
    void sprawdzSpojnosc() const
    {
        QHash<QString, int> uKlientow;
        for (const Wypozyczenie* w : m_w->otwarte()) {
            QVERIFY(m_w->znajdzKlienta(w->idKlienta()));
            for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
                if (!p.zwrocona()) ++uKlientow[p.uid()];
            }
        }
        for (const auto& sztuka : m_w->sprzet()) {
            QCOMPARE(uKlientow.value(sztuka->uid()), sztuka->stan() == StanSprzetu::Wypozyczony ? 1 : 0);
        }
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_pliki = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        QVERIFY(m_pliki->przygotuj());
        m_repozytorium = std::make_unique<RepozytoriumPokazu>(*m_pliki);
        m_zegar = std::make_unique<Zegar>();
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
        m_w->ustawPracownika("anna");
    }

    void duzyMagazyn()
    {
        const size_t sprzetu = m_w->sprzet().size();
        const size_t klientow = m_w->klienci().size();
        const auto dane = zacznij(1);

        QCOMPARE(dane->sprzet().size(), size_t(1000));
        QCOMPARE(m_w->sprzet().size(), sprzetu + 1000);
        QCOMPARE(m_w->klienci().size(), klientow + dane->klienci().size());
        QVERIFY(m_w->znajdzSprzet(NARTY));

        QSet<QString> uidy;
        QSet<QString> typy;
        for (const auto& sztuka : m_w->sprzet()) {
            QVERIFY2(Czytnik::poprawnyUid(sztuka->uid()), qPrintable(sztuka->uid()));
            QVERIFY(!sztuka->nazwa().isEmpty());
            QVERIFY2(!sztuka->cechyTekst().contains("=0"), qPrintable(sztuka->nazwa() + ": " + sztuka->cechyTekst()));
            uidy.insert(sztuka->uid());
            typy.insert(sztuka->typ());
        }
        QCOMPARE(uidy.size(), qsizetype(m_w->sprzet().size()));
        QCOMPARE(typy.size(), 5);

        // Część u klientów, część wolna, część ma wrócić dzisiaj, a kilka jest po terminie
        QVERIFY2(qAbs(dane->zajete(*m_w) - DanePokazu::ZAJETE) < 0.02, qPrintable(QString::number(dane->zajete(*m_w))));
        int naDzis = 0;
        for (const Wypozyczenie* w : m_w->otwarte()) naDzis += w->dataDo() == m_zegar->dzis();
        QVERIFY2(naDzis >= 10, qPrintable(QString::number(naDzis)));
        QVERIFY(m_w->przeterminowane().size() >= 3);
        QVERIFY(m_w->wypozyczenia().size() > 3 * m_w->otwarte().size());
        sprawdzSpojnosc();
    }

    // Żadna sztuka nie jest w historii naraz w dwóch wypożyczeniach
    void historiaBezPowtorzen()
    {
        const auto dane = zacznij(2);
        QHash<QString, QDate> wolnaOd;
        QSet<QString> numery;
        for (const Wypozyczenie& w : dane->wypozyczenia()) {
            QVERIFY(!numery.contains(w.id()));
            numery.insert(w.id());
            QVERIFY(w.dataOd() <= m_zegar->dzis());
            QVERIFY(w.sumaCen() > 0);
            QVERIFY(ZALOGA.contains(w.pracownik()));
            for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
                QVERIFY2(!wolnaOd.contains(p.uid()) || wolnaOd.value(p.uid()) <= w.dataOd(), qPrintable(w.id() + " " + p.uid()));
                wolnaOd[p.uid()] = p.zwrocona() ? p.dataZwrotu() : QDate(9999, 1, 1);
                QVERIFY(!p.zwrocona() || p.dataZwrotu() <= w.dataDo() || p.kara() > 0);   // spóźnienie zawsze kosztuje
            }
        }
    }

    void toSamoZiarno()
    {
        const DanePokazu a(*m_w, ZALOGA, 7);
        const DanePokazu b(*m_w, ZALOGA, 7);
        const DanePokazu c(*m_w, ZALOGA, 8);
        QCOMPARE(a.sprzet().front()->uid(), b.sprzet().front()->uid());
        QCOMPARE(a.wypozyczenia().size(), b.wypozyczenia().size());
        QCOMPARE(a.klienci().back().pelneNazwisko(), b.klienci().back().pelneNazwisko());
        QVERIFY(a.sprzet().front()->uid() != c.sprzet().front()->uid());
    }

    void ruchNaZywo()
    {
        const auto dane = zacznij(3);
        QMap<QString, QString> prawdziwe;   // prawdziwy sprzęt i jego stan
        for (const auto& sztuka : m_w->sprzet()) {
            if (!dane->nalezy(sztuka->uid())) prawdziwe.insert(sztuka->uid(), stanNaTekst(sztuka->stan()));
        }
        // Wypożyczenie zrobione ręcznie w czasie pokazu też ma zostać w spokoju
        QString reczne;
        QVERIFY(m_w->wypozycz(m_w->klienci().front().id(), {NARTY}, 1, &reczne));
        prawdziwe[NARTY] = "wypozyczony";

        SymulacjaRuchu symulacja(*m_w, dane, ZALOGA, *m_zegar);
        QMap<int, int> rodzaje;
        connect(&symulacja, &SymulacjaRuchu::zdarzenie, this, [&rodzaje](const ZdarzenieRuchu::Wpis& wpis) {
            ++rodzaje[int(wpis.rodzaj)];
            QVERIFY(!wpis.tytul.isEmpty() && !wpis.opis.isEmpty());
        });
        const size_t naPoczatku = m_w->wypozyczenia().size();
        for (int i = 0; i < 600; ++i) {
            symulacja.krok();
            const double zajete = dane->zajete(*m_w);
            QVERIFY2(zajete > 0.4 && zajete < 0.7, qPrintable(QString("krok %1: %2").arg(i).arg(zajete)));
            if (i % 100 == 0) sprawdzSpojnosc();
        }
        sprawdzSpojnosc();
        QVERIFY(m_w->wypozyczenia().size() > naPoczatku + 150);
        QCOMPARE(rodzaje.size(), 4);   // wypożyczenia, zwroty, zwroty z opłatą, przedłużenia i naprawy
        QCOMPARE(m_w->pracownik(), QString("anna"));

        for (auto p = prawdziwe.cbegin(); p != prawdziwe.cend(); ++p) {
            QCOMPARE(stanNaTekst(m_w->znajdzSprzet(p.key())->stan()), p.value());
        }
        QVERIFY(m_w->znajdzWypozyczenie(reczne)->otwarte());
    }

    // Przesunięcie daty w symulacji czasu: spóźnieni oddają z karą, a ruch trwa dalej
    void ruchPoZmianieDaty()
    {
        const auto dane = zacznij(4);
        SymulacjaRuchu symulacja(*m_w, dane, ZALOGA, *m_zegar);
        double kary = 0.0;
        connect(&symulacja, &SymulacjaRuchu::zdarzenie, this, [&kary](const ZdarzenieRuchu::Wpis& wpis) {
            if (wpis.tytul.startsWith("Zwrot po terminie")) ++kary;
        });
        m_zegar->przesun(5);
        const size_t spoznionych = m_w->przeterminowane().size();
        QVERIFY(spoznionych > 40);
        for (int i = 0; i < 200; ++i) symulacja.krok();
        QVERIFY(kary > 20);
        QVERIFY(m_w->przeterminowane().size() < spoznionych);
        sprawdzSpojnosc();
    }

    // Cennik bez snowboardów i bez stawek innych niż dzienna
    void ubogiCennik()
    {
        QFile cennik(m_folder->filePath("cennik.txt"));
        QVERIFY(cennik.open(QIODevice::WriteOnly));
        cennik.write("narty;60;300;80;400;1500\nbuty;30;150;40;150;500\nkask;15;100;20;100;250\nkijki;10;50;15;50;120\n");
        cennik.close();
        for (const char* nazwa : {"sprzet.txt", "wypozyczenia.txt", "pozycje.txt", "komplety.txt"}) {
            QFile::remove(m_folder->filePath(nazwa));
        }
        QVERIFY(m_w->wczytaj());
        const auto dane = zacznij(5);
        QCOMPARE(dane->sprzet().size(), size_t(930));
        for (const Wypozyczenie& w : m_w->wypozyczenia()) QCOMPARE(w.taryfa(), QString("dzienna"));
        SymulacjaRuchu symulacja(*m_w, dane, {}, *m_zegar);
        int udanych = 0;
        for (int i = 0; i < 300; ++i) udanych += symulacja.krok();
        QVERIFY(udanych > 250);
        sprawdzSpojnosc();
    }

    // Pokaz nie zmienia plików ani kolejki, a po nim wracają prawdziwe dane i zapisywanie
    void prawdziweDaneNietkniete()
    {
        KolejkaSync kolejka(m_folder->filePath("kolejka_sync.txt"), "ZAKOPANE");
        m_w->ustawKolejke(&kolejka);
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        Pokaz pokaz(okno, *m_w, *m_repozytorium, &kolejka, *m_zegar);
        const QMap<QString, QByteArray> przed = pliki();
        const size_t sprzetu = m_w->sprzet().size();
        const size_t wypozyczen = m_w->wypozyczenia().size();

        QVERIFY(pokaz.zacznij());
        QVERIFY(pokaz.trwa());
        QCOMPARE(m_w->sprzet().size(), sprzetu + 1000);
        for (int i = 0; i < 100; ++i) pokaz.symulacja()->krok();
        QVERIFY(m_w->wypozycz(m_w->klienci().front().id(), {NARTY}, 1));
        QVERIFY(m_w->dodajKlienta("Ala", "Pokazowa", ""));
        QCOMPARE(pliki(), przed);
        QVERIFY(kolejka.pusta());

        QVERIFY(pokaz.zakoncz());
        QVERIFY(!pokaz.trwa());
        QCOMPARE(pliki(), przed);
        QCOMPARE(m_w->sprzet().size(), sprzetu);
        QCOMPARE(m_w->wypozyczenia().size(), wypozyczen);
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());

        QVERIFY(m_w->wypozycz(m_w->klienci().front().id(), {NARTY}, 1));
        QVERIFY(pliki() != przed);
        QCOMPARE(kolejka.rozmiar(), 1);
    }

    // Prawdziwych danych nie da się wczytać: pokaz trwa dalej, bo inaczej wymyślone zapisałyby się w plikach
    void nieudanyPowrot()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        Pokaz pokaz(okno, *m_w, *m_repozytorium, nullptr, *m_zegar);
        QVERIFY(pokaz.zacznij());
        QVERIFY(QFile::rename(m_folder->filePath("cennik.txt"), m_folder->filePath("cennik.bak")));
        const QMap<QString, QByteArray> przed = pliki();
        QVERIFY(!pokaz.zakoncz());
        QVERIFY(pokaz.trwa());
        QVERIFY(m_w->wypozycz(m_w->klienci().front().id(), {NARTY}, 1));
        QCOMPARE(pliki(), przed);

        QVERIFY(QFile::rename(m_folder->filePath("cennik.bak"), m_folder->filePath("cennik.txt")));
        QVERIFY(pokaz.zakoncz());
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());
    }

    // Zegar 20 razy szybszy: ruch jak w prawdziwej wypożyczalni, bez nocy, a po wszystkim znowu prawdziwa data
    void przyspieszonyZegar()
    {
        m_zegar->ustawTempo(600);
        const QDateTime od = m_zegar->teraz();
        QTest::qWait(500);   // 5 minut symulowanego czasu
        const qint64 minelo = od.secsTo(m_zegar->teraz());
        QVERIFY2(minelo >= 240 && minelo <= 900, qPrintable(QString::number(minelo)));
        m_zegar->ustawTempo(0);
        const QDateTime stoi = m_zegar->teraz();
        QTest::qWait(300);
        QCOMPARE(m_zegar->teraz(), stoi);
        m_zegar->koniecTempa();
        QCOMPARE(m_zegar->dzis(), QDate::currentDate());
        QVERIFY(!m_zegar->symulacja());
    }

    void kilkaDniPrzyspieszonych()
    {
        const auto dane = zacznij(7);
        {
            SymulacjaRuchu ruch(*m_w, dane, ZALOGA, *m_zegar);
            QSet<QDate> dni;
            int zdarzen = 0;
            connect(&ruch, &SymulacjaRuchu::zdarzenie, this, [&](const ZdarzenieRuchu::Wpis& wpis) {
                ++zdarzen;
                dni.insert(m_zegar->dzis());
                const Oddzial::Godziny godziny{QTime(8, 0), QTime(20, 0)};
                QVERIFY2(wpis.czas >= godziny.otwarcie.addSecs(-60) && wpis.czas <= godziny.zamkniecie, qPrintable(wpis.czas.toString()));
            });
            ruch.ustawPrzyspieszenie(12000);   // dzień w 3 sekundy
            ruch.uruchom();
            QTRY_VERIFY_WITH_TIMEOUT(dni.size() >= 5, 30000);
            QVERIFY(zdarzen > 100);
            QVERIFY2(m_w->przeterminowane().size() < 60, qPrintable(QString::number(m_w->przeterminowane().size())));
            qInfo("zdarzeń %d, po terminie %d, zajęte %.2f", zdarzen, int(m_w->przeterminowane().size()), dane->zajete(*m_w));
        }
        QVERIFY(!m_zegar->symulacja());
        sprawdzSpojnosc();
    }

    // Pozycja w menu „Symulacja ruchu” jest widoczna tylko w trybie debugowania i od razu przyspiesza zegar
    void przyspieszonyZMenu()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        okno.show();
        Pokaz pokaz(okno, *m_w, *m_repozytorium, nullptr, *m_zegar);
        QMenu* menu = nullptr;
        QAction* szybki = nullptr;
        for (QMenu* m : okno.findChildren<QMenu*>()) {
            for (QAction* a : m->actions()) {
                if (!a->text().contains("szybszym")) continue;
                menu = m;
                szybki = a;
            }
        }
        QVERIFY(szybki);
        okno.ustawTrybDebug(false);
        QVERIFY(!menu->menuAction()->isVisible());
        okno.ustawTrybDebug(true);
        QVERIFY(menu->menuAction()->isVisible());
        szybki->trigger();
        QVERIFY(pokaz.trwa());
        QCOMPARE(pokaz.symulacja()->przyspieszenie(), 20);
        QCOMPARE(m_zegar->tempo(), 20);
        okno.ustawTrybDebug(false);   // koniec pokazu i znowu prawdziwy czas
        QVERIFY(!pokaz.trwa());
        QCOMPARE(m_zegar->tempo(), 1);
        QVERIFY(!m_zegar->symulacja());
    }

    void pokazWOknie()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        auto* ekran = new EkranSprzet(*m_w);
        okno.ustawEkran(OknoGlowne::Ekran::Sprzet, ekran);
        okno.przejdzDo(OknoGlowne::Ekran::Sprzet);
        okno.show();
        okno.ustawTrybDebug(true);
        Pokaz pokaz(okno, *m_w, *m_repozytorium, nullptr, *m_zegar);
        pokaz.dodajEkran(ekran, [ekran] { ekran->odswiez(); });

        QVERIFY(pokaz.zacznij());
        auto* tabela = ekran->findChild<QTableWidget*>();
        QCOMPARE(tabela->rowCount(), int(m_w->sprzet().size()));
        QVERIFY(okno.findChild<QDockWidget*>());

        // Lista, którą ktoś przewinął, zostaje na swoim miejscu
        tabela->verticalScrollBar()->setValue(500);
        int zdarzen = 0;
        connect(pokaz.symulacja(), &SymulacjaRuchu::zdarzenie, this, [&zdarzen] { ++zdarzen; });
        pokaz.symulacja()->ustawOdstep(20);
        QTRY_VERIFY(zdarzen >= 5);
        QCOMPARE(tabela->verticalScrollBar()->value(), 500);

        // Przy otwartym okienku nic się nie zmienia
        QMessageBox okienko(&okno);
        okienko.open();
        const int przedtem = zdarzen;
        QTest::qWait(200);
        QCOMPARE(zdarzen, przedtem);
        okienko.close();
        QTRY_VERIFY(zdarzen > przedtem);

        // Wyjście z trybu debugowania kończy pokaz
        okno.ustawTrybDebug(false);
        QVERIFY(!pokaz.trwa());
        QVERIFY(!okno.findChild<QDockWidget*>());
        QCOMPARE(tabela->rowCount(), int(m_w->sprzet().size()));
        QVERIFY(m_w->sprzet().size() < 100);
    }

    // Wymyślony klient oddaje sprzęt sam, kiedy ktoś ma jego wypożyczenie otwarte na ekranie Zwrot
    void zwrotOtwartyNaEkranie()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        auto* ekran = new EkranZwrot(*m_w);
        okno.ustawEkran(OknoGlowne::Ekran::Zwrot, ekran);
        okno.przejdzDo(OknoGlowne::Ekran::Zwrot);
        okno.show();
        Pokaz pokaz(okno, *m_w, *m_repozytorium, nullptr, *m_zegar);
        pokaz.dodajEkran(ekran, [ekran] { ekran->odswiez(); });
        QVERIFY(pokaz.zacznij());
        pokaz.symulacja()->wstrzymaj();

        const auto przycisk = [ekran](const QString& tekst) {
            for (QPushButton* p : ekran->findChildren<QPushButton*>()) {
                if (p->text().startsWith(tekst)) return p;
            }
            return static_cast<QPushButton*>(nullptr);
        };
        QStringList naDzis;
        for (const Wypozyczenie* w : m_w->otwarte()) {
            if (w->dataDo() == m_zegar->dzis() && w->pozycje().size() > 1) naDzis << w->id();
        }
        QVERIFY(naDzis.size() > 2);
        const auto otworz = [ekran](const QString& id) {
            auto* szukaj = ekran->findChild<QLineEdit*>();
            szukaj->clear();
            QTest::keyClicks(szukaj, id);
            QTest::keyClick(szukaj, Qt::Key_Return);
        };

        // Ręczny zwrot w czasie pokazu działa jak zwykle
        otworz(naDzis[0]);
        QTRY_VERIFY(przycisk("Zaznacz wszystkie"));
        przycisk("Zaznacz wszystkie")->click();
        przycisk("Zwróć zaznaczone (")->click();
        QVERIFY(!m_w->znajdzWypozyczenie(naDzis[0])->otwarte());

        otworz(naDzis[1]);
        QTRY_VERIFY(przycisk("Zaznacz wszystkie")->isEnabled());
        przycisk("Zaznacz wszystkie")->click();
        QVERIFY(przycisk("Zwróć zaznaczone (")->isEnabled());
        for (int i = 0; i < 1000 && m_w->znajdzWypozyczenie(naDzis[1])->otwarte(); ++i) pokaz.symulacja()->krok();
        QVERIFY(!m_w->znajdzWypozyczenie(naDzis[1])->otwarte());
        QVERIFY(!przycisk("Zwróć zaznaczone")->isEnabled());
        QCOMPARE(ekran->findChild<QTableWidget*>()->rowCount(), int(m_w->znajdzWypozyczenie(naDzis[1])->pozycje().size()));

        // Po pokazie nie zostaje wypożyczenie, którego już nie ma
        QVERIFY(pokaz.zakoncz());
        ekran->wyczysc();
        QCOMPARE(ekran->findChild<QTableWidget*>()->rowCount(), 0);
        QVERIFY(!m_w->znajdzWypozyczenie(naDzis[1]));
    }
};

QTEST_MAIN(TestSymulacja)
#include "test_symulacja.moc"
