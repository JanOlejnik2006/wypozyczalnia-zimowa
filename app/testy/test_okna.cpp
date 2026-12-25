// Testy okien bez ekranu (Qt „offscreen”): skan, gdy otwarte jest okienko, zwrot bez skanu, opłata za uszkodzenie,
// długa lista klientów, wypożyczenie bez okienek, obniżka kary, wymiana, dokumenty PDF.

#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFile>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>

#include "czytnik/czytnik_klawiatura.h"
#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dokumenty/dokument.h"
#include "gui/ekran_dzis.h"
#include "gui/ekran_klienci.h"
#include "gui/ekran_sprzet.h"
#include "gui/ekran_wypozyczenie.h"
#include "gui/ekran_zwrot.h"
#include "gui/kierunek_skanu.h"
#include "gui/okno_glowne.h"
#include "gui/okno_klienta.h"
#include "gui/kwota.h"
#include "gui/okno_doboru.h"
#include "gui/okno_obnizki.h"
#include "gui/okno_przedluzenia_kilku.h"
#include "gui/okno_serii_zwrotow.h"
#include "gui/pasek_platnosci.h"
#include "gui/oplata_uszkodzenia.h"
#include "gui/okno_sprzetu.h"
#include "gui/okno_wymiany.h"
#include "gui/polskie_przyciski.h"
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
            auto* pytanie = qobject_cast<OknoOplaty*>(QApplication::activeModalWidget());
            QVERIFY(pytanie);
            pytanie->findChild<QDoubleSpinBox*>()->setValue(kwota);
            zatwierdz ? pytanie->accept() : pytanie->reject();
        });
    }

    static void kliknij(QWidget& ekran, const QString& poczatek)
    {
        for (QPushButton* przycisk : ekran.findChildren<QPushButton*>()) {
            if (przycisk->text().startsWith(poczatek)) {
                QVERIFY2(przycisk->isEnabled(), qPrintable(poczatek));
                przycisk->click();
                return;
            }
        }
        QFAIL(qPrintable("brak przycisku " + poczatek));
    }

    static bool widac(const QWidget& ekran, const QString& tekst)
    {
        for (const QLabel* napis : ekran.findChildren<QLabel*>()) {
            if (napis->isVisible() && napis->text().contains(tekst)) return true;
        }
        return false;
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
        QCOMPARE(pola.size(), 4);   // UID, nazwa, długość, DIN
        QCOMPARE(pola[1]->text(), QString("Narty allmountain 170"));
        QCOMPARE(pola[2]->text(), QString("170"));
        QCOMPARE(pola[3]->text(), QString("8"));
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
        QTRY_COMPARE(tabela->item(1, KOL_USZKODZONY)->text(), QString("120,00") + QChar(QChar::Nbsp) + "zł");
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

    // Całe wypożyczenie bez myszy przy kliencie i bez okienek, które blokowałyby następny skan
    void wypozyczenieBezOkienek()
    {
        EkranWypozyczenie ekran(*m_w);
        ekran.show();
        auto* szukaj = ekran.findChild<QLineEdit*>();
        QTest::keyClicks(szukaj, "nowak");
        QTest::keyClick(szukaj, Qt::Key_Return);
        QVERIFY(widac(ekran, "Nowak"));
        ekran.obsluzTag(NARTY);

        // Liczba dni i kalendarz to jedno ustawienie; tydzień wychodzi taniej w taryfie tygodniowej
        auto* dni = ekran.findChild<QSpinBox*>();
        auto* zwrot = ekran.findChild<QDateEdit*>();
        zwrot->setDate(m_zegar->dzis().addDays(7));
        QCOMPARE(dni->value(), 7);
        dni->setValue(8);
        QCOMPARE(zwrot->date(), m_zegar->dzis().addDays(8));
        dni->setValue(7);
        QVERIFY(widac(ekran, "stawka tygodniowa"));

        kliknij(ekran, "Wypożycz");
        QVERIFY(!QApplication::activeModalWidget());
        QCOMPARE(m_w->wypozyczenia().size(), std::size_t(1));
        QCOMPARE(m_w->wypozyczenia().front().sumaCen(), 300.0);
        QVERIFY(widac(ekran, zl(600.0)));       // potwierdzenie zostaje na ekranie
        ekran.obsluzTag(BUTY);
        QCOMPARE(ekran.findChild<QTableWidget*>()->rowCount(), 1);
    }

    void obnizkaIPodzial()
    {
        const QMap<QString, double> czesci = OknoObnizki::podziel({{"A", 80.0}, {"B", 40.0}, {"C", 20.0}}, 100.0);
        QCOMPARE(czesci["A"] + czesci["B"] + czesci["C"], 100.0);
        QCOMPARE(czesci["A"], 57.14);
        QCOMPARE(OknoObnizki::podziel({{"A", 80.0}}, 0.0)["A"], 0.0);

        QString id;
        QVERIFY(m_w->wypozycz("K000001", {NARTY, BUTY}, 1, &id));
        m_zegar->przesun(2);
        EkranZwrot ekran(*m_w);
        ekran.show();
        ekran.obsluzTag(NARTY);
        ekran.obsluzTag(BUTY);
        QVERIFY(widac(ekran, zl(450.0 - 120.0)));   // zapowiedź: 80 + 40 zł kary z kaucji 450 zł

        QTimer::singleShot(200, this, [] {
            auto* okno = qobject_cast<OknoObnizki*>(QApplication::activeModalWidget());
            QVERIFY(okno);
            okno->findChild<QDoubleSpinBox*>()->setValue(60.0);
            QPushButton* zatwierdz = okno->findChildren<QPushButton*>().first();
            QVERIFY(!zatwierdz->isEnabled());       // najpierw powód
            for (QLineEdit* pole : okno->findChildren<QLineEdit*>()) {
                if (pole->parent() == okno) pole->setText("lawina");
            }
            QVERIFY(zatwierdz->isEnabled());
            okno->accept();
        });
        kliknij(ekran, "Obniż karę");
        QVERIFY(widac(ekran, zl(390.0)));
        kliknij(ekran, "Zwróć zaznaczone");
        const Wypozyczenie* w = m_w->znajdzWypozyczenie(id);
        QCOMPARE(w->sumaKar(), 60.0);
        QCOMPARE(w->pozycja(BUTY)->uwagi(), QString("lawina"));
    }

    // Nową parę można zeskanować w okienku; przyjmuje tylko wolne sztuki tego samego rodzaju
    void wymianaWOknie()
    {
        QVERIFY(m_w->wypozycz("K000001", {BUTY}, 1));
        OknoWymiany okno(*m_w, BUTY);
        okno.show();
        QCOMPARE(okno.findChild<QListWidget*>()->count(), 2);
        QVERIFY(okno.uidNowej().isEmpty());
        QVERIFY(!okno.przyjmijSkan(NARTY));
        QVERIFY(okno.przyjmijSkan("22EED56A"));
        QCOMPARE(okno.uidNowej(), QString("22EED56A"));
    }

    void dokumentyPdf()
    {
        QString id;
        QVERIFY(m_w->wypozycz("K000001", {NARTY, BUTY}, 2, &id));
        const Konfiguracja firma;
        const auto umowa = Dokument::utworz(*m_w, *m_w->znajdzWypozyczenie(id), firma);
        QVERIFY(umowa->tytul().startsWith("Umowa"));
        QVERIFY(umowa->html().contains("Nowak"));
        QVERIFY(umowa->html().contains(zl(180.0 + 450.0)));
        const QString plik = m_folder->filePath("umowa.pdf");
        QString blad;
        QVERIFY2(umowa->zapiszPdf(plik, &blad), qPrintable(blad));
        QFile pdf(plik);
        QVERIFY(pdf.open(QIODevice::ReadOnly));
        QVERIFY(pdf.read(5) == "%PDF-");
        QVERIFY(!umowa->zapiszPdf(m_folder->filePath("brak/umowa.pdf"), &blad));

        QVERIFY(m_w->zwroc(NARTY, false));
        QVERIFY(m_w->zwroc(BUTY, true, nullptr, nullptr, 100.0));
        const auto rozliczenie = Dokument::utworz(*m_w, *m_w->znajdzWypozyczenie(id), firma);
        QVERIFY(rozliczenie->tytul().startsWith("Rozliczenie"));
        QVERIFY(rozliczenie->html().contains("Do zwrotu klientowi: " + zl(350.0)));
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
        QCOMPARE(wyniki->count(), 1);     // bez szukania same wskazówki, żadnych nazwisk
        QVERIFY(!(wyniki->item(0)->flags() & Qt::ItemIsSelectable));
        wypozyczenie.findChild<QLineEdit*>()->setText("testowy");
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

    // Seria takich samych sztuk: po wpisaniu danych wystarcza skanowanie
    void seriaSprzetu()
    {
        const std::size_t przedtem = m_w->sprzet().size();
        OknoSprzetu okno(*m_w, "AABBCC01");
        okno.show();
        const QList<QLineEdit*> pola = okno.findChildren<QLineEdit*>();
        okno.findChild<QComboBox*>()->setCurrentText("kask");
        QVERIFY(!pola[3]->isVisible());   // DIN tylko przy nartach
        pola[1]->setText("Kask Uvex");
        pola[2]->setText("M");
        okno.findChild<QCheckBox*>()->setChecked(true);
        for (const char* uid : {"AABBCC01", "AABBCC02", "AABBCC02", "AABBCC03"}) okno.przyjmijSkan(uid);
        QVERIFY(!QApplication::activeModalWidget());
        QCOMPARE(okno.dodane(), (QStringList{"AABBCC01", "AABBCC02", "AABBCC03"}));   // ta sama naklejka dwa razy = raz
        QCOMPARE(m_w->sprzet().size(), przedtem + 3);
        QCOMPARE(m_w->znajdzSprzet("AABBCC03")->cechyTekst(), QString("rozmiar=M"));
    }

    // Skan z dowolnej zakładki trafia tam, gdzie ze sprzętem można coś zrobić
    void kierunekSkanu()
    {
        using Ekran = OknoGlowne::Ekran;
        QVERIFY(m_w->wypozycz("K000001", {NARTY}, 1));
        QVERIFY(m_w->zmienStan(KASK, StanSprzetu::WSerwisie));
        QCOMPARE(ekranDlaSkanu(*m_w, NARTY, Ekran::Dzis, true), Ekran::Zwrot);
        QCOMPARE(ekranDlaSkanu(*m_w, BUTY, Ekran::Klienci, true), Ekran::Wypozyczenie);
        QCOMPARE(ekranDlaSkanu(*m_w, KASK, Ekran::Raporty, true), Ekran::Sprzet);
        QCOMPARE(ekranDlaSkanu(*m_w, "AABBCCDD", Ekran::Dzis, true), Ekran::Zwrot);   // może być z innego oddziału
        QCOMPARE(ekranDlaSkanu(*m_w, NARTY, Ekran::Sprzet, true), Ekran::Sprzet);
        QCOMPARE(ekranDlaSkanu(*m_w, NARTY, Ekran::Wypozyczenie, true), Ekran::Zwrot);
        QCOMPARE(ekranDlaSkanu(*m_w, NARTY, Ekran::Wypozyczenie, false), Ekran::Wypozyczenie);   // zaczęte zostaje
        QCOMPARE(ekranDlaSkanu(*m_w, BUTY, Ekran::Zwrot, true), Ekran::Wypozyczenie);
        QCOMPARE(ekranDlaSkanu(*m_w, BUTY, Ekran::Zwrot, false), Ekran::Zwrot);
    }

    // Odmowa jest widoczna na całej szerokości okna, następny dobry komunikat ją zdejmuje
    void pasekBledu()
    {
        OknoGlowne okno("ZAKOPANE", "brak", *m_zegar);
        okno.show();
        okno.pokazKomunikat("Narty są w serwisie", true);
        int widoczne = 0;
        for (const QLabel* napis : okno.findChildren<QLabel*>()) widoczne += napis->isVisible() && napis->text() == "Narty są w serwisie";
        QCOMPARE(widoczne, 1);
        okno.pokazKomunikat("Zeskanowano");
        QVERIFY(!widac(okno, "Narty są w serwisie"));
    }

    void ekranDzis()
    {
        QString id;
        QVERIFY(m_w->wypozycz("K000001", {NARTY}, 1, &id));
        EkranDzis ekran(*m_w);
        ekran.show();
        const QList<QTableWidget*> tabele = ekran.findChildren<QTableWidget*>();   // wydania, zwroty, spóźnione
        QCOMPARE(tabele[1]->rowCount(), 0);
        m_zegar->przesun(1);
        QCOMPARE(tabele[1]->rowCount(), 1);
        m_zegar->przesun(2);
        QCOMPARE(tabele[1]->rowCount(), 0);
        QCOMPARE(tabele[2]->rowCount(), 1);
        QCOMPARE(tabele[2]->item(0, 2)->text(), QString("2 dni"));
        QStringList otwarte;
        connect(&ekran, &EkranDzis::otworz, this, [&otwarte](const QString& w) { otwarte << w; });
        emit tabele[2]->cellDoubleClicked(0, 0);
        QCOMPARE(otwarte, QStringList{id});

        EkranZwrot zwrot(*m_w);
        zwrot.show();
        QVERIFY(zwrot.pusty());
        zwrot.otworz(id);
        QVERIFY(!zwrot.pusty());
    }

    // Ten sam klient dodawany drugi raz: program proponuje tego z listy
    void klientJuzJest()
    {
        const Klient znany = *m_w->znajdzKlienta("K000001");
        const std::size_t przedtem = m_w->klienci().size();
        OknoKlienta okno(*m_w, QString());
        okno.show();
        const QList<QLineEdit*> pola = okno.findChildren<QLineEdit*>();
        pola[0]->setText("Ktoś");
        pola[1]->setText(znany.nazwisko().toUpper());
        pola[2]->setText("+48 " + znany.telefon());
        QTimer::singleShot(200, this, [] {
            auto* pytanie = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(pytanie);
            pytanie->button(QMessageBox::Yes)->click();
        });
        QTest::keyClick(pola[2], Qt::Key_Return);
        QCOMPARE(okno.idKlienta(), QString("K000001"));
        QVERIFY(okno.istnial());
        QCOMPARE(m_w->klienci().size(), przedtem);
    }

    // Pomyłka przy ladzie: cofnięcie oddaje sprzęt, a dane wracają do formularza
    void cofniecieWypozyczenia()
    {
        EkranWypozyczenie ekran(*m_w);
        ekran.show();
        ekran.pokazKlienta("K000001");
        ekran.obsluzTag(NARTY);
        kliknij(ekran, "Wypożycz");
        QCOMPARE(m_w->platnosci().size(), std::size_t(1));
        QCOMPARE(m_w->platnosci().front().kwota, 360.0);   // 60 zł + 300 zł kaucji
        QTimer::singleShot(200, this, [] {
            auto* pytanie = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(pytanie && pytanie->text().contains(zl(360.0)));
            pytanie->button(QMessageBox::Yes)->click();
        });
        kliknij(ekran, "Cofnij");
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());
        QVERIFY(m_w->platnosci().empty());
        QVERIFY(widac(ekran, "Nowak"));
        QCOMPARE(ekran.findChild<QTableWidget*>()->rowCount(), 1);
    }

    // Dwa wypożyczenia naraz: pierwszy klient przymierza buty, drugi już płaci
    void odlozoneNaChwile()
    {
        EkranWypozyczenie ekran(*m_w);
        ekran.show();
        ekran.pokazKlienta("K000001");
        ekran.obsluzTag(NARTY);
        kliknij(ekran, "Odłóż na chwilę");
        QVERIFY(ekran.pusty());
        ekran.obsluzTag(NARTY);   // te narty czekają na pierwszego klienta
        QCOMPARE(ekran.findChild<QTableWidget*>()->rowCount(), 0);
        ekran.pokazKlienta("K000002");
        ekran.obsluzTag(BUTY);
        for (QPushButton* przycisk : ekran.findChildren<QPushButton*>()) {
            if (przycisk->text() == "Odłożone (1)") przycisk->menu()->actions().first()->trigger();
        }
        QCOMPARE(ekran.findChild<QTableWidget*>()->item(0, 0)->text(), NARTY);
        kliknij(ekran, "Wypożycz");
        QCOMPARE(m_w->wypozyczenia().back().idKlienta(), QString("K000001"));
        QTRY_VERIFY(!ekran.findChildren<QPushButton*>().isEmpty());
    }

    void zwrotJednymPrzyciskiem()
    {
        QString id;
        QVERIFY(m_w->wypozycz("K000001", {NARTY, BUTY}, 1, &id));
        EkranZwrot ekran(*m_w);
        ekran.show();
        ekran.obsluzTag(NARTY);
        QVERIFY(widac(ekran, "Brakuje jeszcze: Buty narciarskie 42"));
        kliknij(ekran, "Oddaje wszystko");
        QVERIFY(!m_w->znajdzWypozyczenie(id)->otwarte());
        QCOMPARE(m_w->platnosci().back().kwota, -450.0);

        // Z karą najpierw kwota, potem drugie kliknięcie
        QVERIFY(m_w->wypozycz("K000001", {NARTY}, 1, &id));
        m_zegar->przesun(2);
        ekran.obsluzTag(NARTY);
        kliknij(ekran, "Oddaje wszystko");
        QVERIFY(m_w->znajdzWypozyczenie(id)->otwarte());
        kliknij(ekran, "Zwróć zaznaczone");
        QCOMPARE(m_w->platnosci().back().kwota, -(300.0 - 80.0));
    }

    void seriaZwrotow()
    {
        QVERIFY(m_w->wypozycz("K000001", {NARTY}, 1));
        QVERIFY(m_w->wypozycz("K000002", {BUTY, KASK}, 1));
        OknoSeriiZwrotow okno(*m_w);
        okno.show();
        QVERIFY(okno.przyjmijSkan(NARTY));
        QVERIFY(okno.przyjmijSkan(BUTY));
        QVERIFY(okno.przyjmijSkan(BUTY));          // drugi raz ta sama naklejka nic nie zmienia
        QVERIFY(!okno.przyjmijSkan("0CC3B042"));   // nie jest wypożyczony
        QCOMPARE(okno.findChild<QTableWidget*>()->rowCount(), 2);
        QVERIFY(widac(okno, "Anna Nowak: <b>oddaj"));
        kliknij(okno, "Przyjmij");
        QCOMPARE(okno.przyjete(), 2);
        QCOMPARE(m_w->otwarte().size(), std::size_t(1));   // kask jeszcze u klienta
        QCOMPARE(m_w->platnosci().size(), std::size_t(1));
        QVERIFY(m_w->cofnij());
        QCOMPARE(m_w->otwarte().size(), std::size_t(2));
    }

    void przedluzenieKilku()
    {
        QVERIFY(m_w->wypozycz("K000001", {NARTY}, 1));
        QVERIFY(m_w->wypozycz("K000002", {BUTY}, 1));
        OknoPrzedluzeniaKilku okno(*m_w);
        okno.show();
        auto* tabela = okno.findChild<QTableWidget*>();
        QCOMPARE(tabela->rowCount(), 2);
        tabela->item(0, 0)->setCheckState(Qt::Checked);
        tabela->item(1, 0)->setCheckState(Qt::Checked);
        okno.findChild<QSpinBox*>()->setValue(2);
        QVERIFY(widac(okno, zl(180.0)));   // 2 × (60 + 30)
        kliknij(okno, "Przedłuż");
        QCOMPARE(okno.przedluzone(), 2);
        for (const Wypozyczenie* w : m_w->otwarte()) QCOMPARE(w->dataDo(), m_zegar->dzis().addDays(3));
    }

    void resztaIDobor()
    {
        PasekPlatnosci pasek;
        pasek.show();
        pasek.ustawKwote(360.0);
        pasek.findChild<QDoubleSpinBox*>()->setValue(400.0);
        QVERIFY(widac(pasek, "Reszta: " + zl(40.0)));
        pasek.findChild<QComboBox*>()->setCurrentIndex(1);
        QVERIFY(!pasek.findChild<QDoubleSpinBox*>()->isVisible());

        OknoDoboru okno(*m_w, "K000001");
        okno.show();
        const QList<QDoubleSpinBox*> pola = okno.findChildren<QDoubleSpinBox*>();
        pola[0]->setValue(180);   // wzrost → narty 165–175, kijki 122–130
        pola[1]->setValue(27);    // stopa → but 42
        auto* tabela = okno.findChild<QTableWidget*>();
        QCOMPARE(tabela->rowCount(), 3);
        QCOMPARE(tabela->item(0, 2)->text(), QString("Narty allmountain 170"));
        QCOMPARE(tabela->item(1, 2)->text(), QString("Kijki 130"));
        QCOMPARE(tabela->item(2, 2)->text(), QString("Buty narciarskie 42"));
        okno.findChild<QCheckBox*>()->setChecked(true);
        kliknij(okno, okno.findChildren<QPushButton*>().last()->text());
        QCOMPARE(m_w->znajdzKlienta("K000001")->opisMiar(), QString("180 cm, but 42"));
    }

    void drobnaNaprawa()
    {
        Cennik cennik;
        cennik.dodajNaprawe({"narty", "Ostrzenie", 40.0});
        cennik.dodajNaprawe({"buty", "Klamra", 30.0});
        OknoOplaty okno(*m_w->znajdzSprzet(NARTY), cennik, 400.0);
        auto* lista = okno.findChild<QComboBox*>();
        QCOMPARE(lista->count(), 1);
        QCOMPARE(okno.kwota(), 400.0);
        lista->setCurrentIndex(0);
        emit lista->activated(0);
        QCOMPARE(okno.kwota(), 40.0);
        QCOMPARE(okno.usterka(), QString("Ostrzenie"));
    }

    void polskiePrzyciski()
    {
        PolskiePrzyciski polski;
        QCOMPARE(polski.translate("QPlatformTheme", "Cancel"), QString("Anuluj"));
        QCOMPARE(polski.translate("QPlatformTheme", "&Yes"), QString("Tak"));
        QVERIFY(polski.translate("QLineEdit", "Cancel").isEmpty());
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
