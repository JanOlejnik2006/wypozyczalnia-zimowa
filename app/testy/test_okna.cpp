// Testy okien bez ekranu (Qt „offscreen”): skan, gdy otwarte jest okienko.

#include <QtTest>

#include <QInputDialog>
#include <QTemporaryDir>

#include "czytnik/czytnik_klawiatura.h"
#include "dane/repozytorium_plikowe.h"
#include "gui/okno_glowne.h"
#include "gui/okno_sprzetu.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const QString NARTY = "6CB3DC42";

}  // namespace

class TestOkna : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<Wypozyczalnia> m_w;

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        QVERIFY(m_repozytorium->przygotuj());
        m_zegar = std::make_unique<Zegar>();
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
    }

    // Skan przy otwartym okienku trafia tylko do niego, a nie do ekranu pod spodem
    void skanPrzyOtwartymOkienku()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        okno.show();
        okno.ustawTrybDebug(true);   // wpisywanie UID zamiast czytnika
        auto* czytnik = okno.findChild<CzytnikKlawiatura*>();
        QVERIFY(czytnik);
        QStringList naEkran;
        connect(&okno, &OknoGlowne::tagZeskanowany, this, [&naEkran](const QString& uid) { naEkran << uid; });

        QVERIFY(czytnik->wprowadz(NARTY));
        QCOMPARE(naEkran, QStringList{NARTY});

        OknoSprzetu nowySprzet(*m_w, QString(), &okno);
        nowySprzet.open();
        QVERIFY(czytnik->wprowadz("AABBCCDD"));
        QCOMPARE(nowySprzet.uid(), QString("AABBCCDD"));
        QCOMPARE(naEkran.size(), 1);
        nowySprzet.close();

        QInputDialog pytanie(&okno);
        pytanie.open();
        QVERIFY(czytnik->wprowadz(NARTY));
        QCOMPARE(naEkran.size(), 1);
        pytanie.close();

        QVERIFY(czytnik->wprowadz(NARTY));
        QCOMPARE(naEkran.size(), 2);
    }
};

QTEST_MAIN(TestOkna)
#include "test_okna.moc"
