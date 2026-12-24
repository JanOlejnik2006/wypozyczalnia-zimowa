// Testy okien bez ekranu (Qt „offscreen”): skan, gdy otwarte jest okienko, zwrot bez skanu, opłata za uszkodzenie,
// długa lista klientów.

#include <QtTest>

#include <QCompleter>
#include <QFile>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>

#include "czytnik/czytnik_klawiatura.h"
#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "gui/ekran_klienci.h"
#include "gui/ekran_sprzet.h"
#include "gui/ekran_wypozyczenie.h"
#include "gui/ekran_zwrot.h"
#include "gui/okno_glowne.h"
#include "gui/okno_sprzetu.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const QString NARTY = "6CB3DC42";
const QString BUTY = "A214986A";
const QString KASK = "D0AC75E7";

}  // namespace

class TestOkna : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<Wypozyczalnia> m_w;

    // Wpisuje kwotę w okienko, które zaraz się otworzy, i zatwierdza je (albo anuluje)
    void odpowiedz(double kwota, bool zatwierdz)
    {
        QTimer::singleShot(200, this, [kwota, zatwierdz] {
            auto* pytanie = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            QVERIFY(pytanie);
            pytanie->setDoubleValue(kwota);
            zatwierdz ? pytanie->accept() : pytanie->reject();
        });
    }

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

    // „Popraw dane…”: pola wypełnione, a zeskanowana nowa naklejka zastępuje zniszczoną
    void nowaNaklejkaWOknie()
    {
        OknoSprzetu okno(*m_w, NARTY);
        okno.show();
        const QList<QLineEdit*> pola = okno.findChildren<QLineEdit*>();
        QCOMPARE(pola.size(), 3);   // UID, nazwa, cechy
        QCOMPARE(pola[1]->text(), QString("Narty allmountain 170"));
        QCOMPARE(pola[2]->text(), QString("dlugosc=170,din=8"));
        QVERIFY(okno.przyjmijSkan("AABBCCDD"));
        QTest::keyClick(pola[1], Qt::Key_Return);
        QCOMPARE(okno.result(), int(QDialog::Accepted));
        QCOMPARE(m_w->znajdzSprzet("AABBCCDD")->nazwa(), QString("Narty allmountain 170"));
        QVERIFY(m_w->znajdzSprzet(NARTY)->staraNaklejka());
    }

    // Klient dzwoni albo wszystko zgubił – wypożyczenie z nazwiska, bez skanowania
    void zwrotBezSkanu()
    {
        QString anny;
        QString piotra;
        QVERIFY(m_w->wypozycz("K000001", {NARTY, BUTY}, 2, &anny));
        QVERIFY(m_w->wypozycz("K000002", {KASK}, 2, &piotra));

        EkranZwrot ekran(*m_w);
        ekran.show();
        auto* szukaj = ekran.findChild<QLineEdit*>();
        auto* tabela = ekran.findChild<QTableWidget*>();
        QVERIFY(szukaj && tabela);

        // Jedno pasujące – wystarczy Enter
        QTest::keyClicks(szukaj, "nowak");
        QCOMPARE(szukaj->completer()->model()->rowCount(), 1);
        QTest::keyClick(szukaj, Qt::Key_Return);
        QCOMPARE(tabela->rowCount(), 2);
        QTRY_VERIFY(szukaj->text().isEmpty());

        // Numer pasuje do obu – wybór z listy strzałką
        QTest::keyClicks(szukaj, "00000");
        QCOMPARE(szukaj->completer()->model()->rowCount(), 2);
        QTest::keyClick(szukaj, Qt::Key_Return);
        QCOMPARE(tabela->rowCount(), 2);   // sam Enter niczego nie zgaduje
        QTest::keyClick(szukaj, Qt::Key_Backspace);
        QWidget* lista = szukaj->completer()->popup();
        QTRY_VERIFY(lista->isVisible());
        QTest::keyClick(lista, Qt::Key_Down);
        QTest::keyClick(lista, Qt::Key_Down);
        QTest::keyClick(lista, Qt::Key_Return);
        QCOMPARE(tabela->rowCount(), 1);
        QTRY_VERIFY(szukaj->text().isEmpty());
    }

    // Zaznaczenie „Uszkodzony” pyta o kwotę; anulowanie zdejmuje zaznaczenie
    void oplataZaUszkodzenie()
    {
        QString id;
        QVERIFY(m_w->wypozycz("K000001", {NARTY, BUTY}, 1, &id));
        EkranZwrot ekran(*m_w);
        ekran.show();
        ekran.obsluzTag(NARTY);
        auto* tabela = ekran.findChild<QTableWidget*>();
        constexpr int KOL_ZWROT = 0;
        constexpr int KOL_USZKODZONY = 5;

        odpowiedz(0.0, false);
        tabela->item(1, KOL_USZKODZONY)->setCheckState(Qt::Checked);
        QTRY_COMPARE(tabela->item(1, KOL_USZKODZONY)->checkState(), Qt::Unchecked);
        QCOMPARE(tabela->item(1, KOL_ZWROT)->checkState(), Qt::Unchecked);

        odpowiedz(120.0, true);   // w cenniku 150
        tabela->item(1, KOL_USZKODZONY)->setCheckState(Qt::Checked);
        QTRY_COMPARE(tabela->item(1, KOL_USZKODZONY)->text(), QString("120.00 zł"));
        QCOMPARE(tabela->item(1, KOL_ZWROT)->checkState(), Qt::Checked);

        for (QPushButton* przycisk : ekran.findChildren<QPushButton*>()) {
            if (przycisk->text().startsWith("Zwróć zaznaczone")) przycisk->click();
        }
        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QVERIFY(!w->otwarte());
        QCOMPARE(w->pozycja(NARTY)->kara(), 0.0);
        QCOMPARE(w->pozycja(BUTY)->kara(), 120.0);
        QCOMPARE(m_w->znajdzSprzet(BUTY)->stan(), StanSprzetu::Uszkodzony);
    }

    // Przy wielu klientach lista pokazuje początek, ale nowy klient jest na niej od razu widoczny
    void wieluKlientow()
    {
        QFile plik(m_folder->filePath("klienci.txt"));
        QVERIFY(plik.open(QIODevice::Append));
        for (int i = 6; i <= 500; ++i) plik.write(QString("K%1;Jan;Testowy%1;600%1\n").arg(i, 6, 10, QChar('0')).toUtf8());
        plik.close();
        QVERIFY(m_w->wczytaj());

        EkranKlienci klienci(*m_w);
        klienci.show();
        auto* tabela = klienci.findChild<QTableWidget*>();
        QCOMPARE(tabela->rowCount(), 200);
        klienci.findChild<QLineEdit*>()->setText("testowy000499");
        QCOMPARE(tabela->rowCount(), 1);

        EkranWypozyczenie wypozyczenie(*m_w);
        wypozyczenie.show();
        auto* wyniki = wypozyczenie.findChild<QListWidget*>();
        QCOMPARE(wyniki->count(), 101);   // ostatni wiersz: ilu jeszcze
        QVERIFY(!(wyniki->item(100)->flags() & Qt::ItemIsSelectable));
        QTimer::singleShot(200, this, [] {
            QWidget* okno = QApplication::activeModalWidget();
            const QList<QLineEdit*> pola = okno->findChildren<QLineEdit*>();
            QTest::keyClicks(pola[0], "Ewa");
            QTest::keyClicks(pola[1], "Nowa");
            QTest::keyClick(pola[1], Qt::Key_Return);
        });
        for (QPushButton* przycisk : wypozyczenie.findChildren<QPushButton*>()) {
            if (przycisk->text().startsWith("Nowy klient")) przycisk->click();
        }
        QCOMPARE(wyniki->count(), 1);
        QVERIFY(wyniki->currentItem() && wyniki->currentItem()->text().startsWith("Ewa Nowa"));
    }

    // Gdy okienko czeka na odpowiedź, serwer może podmienić sprzęt, którego dotyczy
    void zmianaZSerweraPrzyOtwartymOkienku()
    {
        QJsonObject wiersz = KolejkaSync::wierszSprzetu(*m_w->znajdzSprzet(NARTY));
        wiersz["uid"] = "AABBCCDD";
        wiersz["lokalizacja"] = "SZCZYRK";
        QVERIFY(m_w->zastosujZSerwera({wiersz}, {}));

        EkranSprzet ekran(*m_w);
        ekran.show();
        ekran.obsluzTag("AABBCCDD");
        QTimer::singleShot(200, this, [this, wiersz]() mutable {
            wiersz["nazwa"] = "Narty 175";
            m_w->zastosujZSerwera({wiersz}, {});
            qobject_cast<QDialog*>(QApplication::activeModalWidget())->accept();   // stan bez zmian: „dostępny”
        });
        for (QPushButton* przycisk : ekran.findChildren<QPushButton*>()) {
            if (przycisk->text().startsWith("Zmień stan")) przycisk->click();
        }
        QCOMPARE(m_w->znajdzSprzet("AABBCCDD")->nazwa(), QString("Narty 175"));
        QVERIFY(m_w->znajdzSprzet("AABBCCDD")->dostepny());
    }
};

QTEST_MAIN(TestOkna)
#include "test_okna.moc"
