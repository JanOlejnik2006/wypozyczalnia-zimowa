// Testy szyfrowania danych klientów: szyfr, kod zapasowy, pliki, kopie, kolejka i klucz przy starcie programu.
// Prawdziwego sejfu systemu testy nie ruszają – mają własny, w pamięci.

#include <QtTest>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QInputDialog>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QTimer>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/sejf_kluczy.h"
#include "dane/szyfr.h"
#include "dane/szyfrowanie_plikow.h"
#include "gui/klucz_danych.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

namespace {

class SejfTestowy : public SejfKluczy {
public:
    Wynik odczytaj(QString& tajne, QString* blad) override
    {
        if (popsuty && blad) *blad = "sejf nie działa";
        tajne = zawartosc;
        return popsuty ? Wynik::Blad : zawartosc.isEmpty() ? Wynik::Brak : Wynik::Jest;
    }
    bool zapisz(const QString& tajne, QString* blad) override
    {
        if (popsuty && blad) *blad = "sejf nie działa";
        if (!popsuty) zawartosc = tajne;
        return !popsuty;
    }
    QString zawartosc;
    bool popsuty = false;
};

}  // namespace

class TestSzyfrowanie : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;

    QByteArray zawartosc(const QString& plik) const
    {
        QFile wejscie(m_folder->filePath(plik));
        return wejscie.open(QIODevice::ReadOnly) ? wejscie.readAll() : QByteArray();
    }
    QByteArray wszystkiePliki() const
    {
        QByteArray wynik;
        QDirIterator pliki(m_folder->path(), {"*.txt"}, QDir::Files, QDirIterator::Subdirectories);
        while (pliki.hasNext()) {
            const QString plik = QDir(m_folder->path()).relativeFilePath(pliki.next());
            if (!plik.endsWith("firma.txt")) wynik += zawartosc(plik);   // w komentarzu ma przykładowe nazwiska
        }
        return wynik;
    }
    // Wpisuje kolejne kody w okienko; na końcu „Anuluj”
    static void wpiszKody(QStringList kody)
    {
        QTimer::singleShot(50, qApp, [kody]() mutable {
            auto* okno = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            if (!okno) return;
            if (kody.isEmpty()) {
                okno->reject();
                return;
            }
            okno->setTextValue(kody.takeFirst());
            wpiszKody(kody);
            okno->accept();
        });
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        QVERIFY(RepozytoriumPlikowe(m_folder->path(), DANE_PRZYKLADOWE).przygotuj());
    }

    void szyfr()
    {
        const Szyfr a = Szyfr::losowy();
        const Szyfr b = Szyfr::losowy();
        for (const QString& tekst : {QString("Zażółć gęślą jaźń"), QString("x"), QString("; # \"json\""), QString(1000, 'k')}) {
            const QString pole = a.zaszyfruj(tekst);
            QVERIFY(Szyfr::zaszyfrowane(pole));
            QVERIFY(!pole.contains(';') && !pole.contains('\n'));
            QCOMPARE(a.odszyfruj(pole).value(), tekst);
            QVERIFY(!b.odszyfruj(pole));
            QVERIFY(a.zaszyfruj(tekst) != pole);   // to samo nazwisko za każdym razem wygląda inaczej
            QString zmienione = pole;
            zmienione[30] = zmienione[30] == 'A' ? 'B' : 'A';
            QVERIFY(!a.odszyfruj(zmienione));
        }
        QCOMPARE(a.zaszyfruj(""), QString());
        QCOMPARE(a.odszyfruj("Nowak").value(), QString("Nowak"));
        QVERIFY(!a.odszyfruj("enc1:"));
        QVERIFY(!a.odszyfruj("enc1:%%%"));
    }

    // Ten sam wynik na każdym systemie i w każdej następnej wersji – inaczej stare dane byłyby nie do odczytania
    void staleWartosci()
    {
        const Szyfr szyfr(QByteArray::fromHex("000102030405060708090a0b0c0d0e0f"));
        QCOMPARE(szyfr.kod(), QString("000G-40R4-0M30-E209-185G-R38E-1YZ4"));
        QCOMPARE(szyfr.odszyfruj("enc1:EBESExQVFhcYGRobHB0eH/OdaptUmg0Ohj0RVgZZmdyQUc3WFEjCRw==").value(), QString("Kowalski"));
    }

    void kodZapasowy()
    {
        for (int i = 0; i < 200; ++i) {
            const Szyfr szyfr = Szyfr::losowy();
            const QString kod = szyfr.kod();
            QCOMPARE(kod.size(), 34);
            QCOMPARE(Szyfr::zKodu(kod)->odcisk(), szyfr.odcisk());
            QCOMPARE(Szyfr::zKodu(" " + kod.toLower().remove('-').replace('0', 'o').replace('1', 'l') + " ")->odcisk(), szyfr.odcisk());
            QVERIFY(!Szyfr::zKodu(kod.chopped(1)));
            QVERIFY(!Szyfr::zKodu(kod + "A"));
        }
        // Jedna zła litera: suma kontrolna przepuszcza średnio 1 na 4096
        const QString kod = Szyfr(QByteArray(16, 'z')).kod();
        int przeszlo = 0;
        for (int i = 0; i < kod.size(); ++i) {
            if (kod[i] == '-') continue;
            QString zly = kod;
            zly[i] = zly[i] == '7' ? '8' : '7';
            przeszlo += Szyfr::zKodu(zly) ? 1 : 0;
        }
        QVERIFY(przeszlo <= 1);
    }

    void pierwszeUruchomienie()
    {
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        QVERIFY(repozytorium.zrobKopie(QDate::currentDate()));   // stara, czytelna kopia
        std::vector<Klient> przed;
        QVERIFY(repozytorium.wczytajKlientow(przed));
        QVERIFY(!przed.empty());

        SejfTestowy sejf;
        const KluczDanych::Wynik klucz = KluczDanych::przygotuj(sejf, m_folder->path());
        QVERIFY(klucz.szyfr && klucz.blad.isEmpty() && klucz.ostrzezenie.isEmpty());
        QCOMPARE(sejf.zawartosc, klucz.szyfr->kod());
        const QByteArray pliki = wszystkiePliki();
        for (const Klient& k : przed) {
            QVERIFY(!pliki.contains(k.nazwisko().toUtf8()));
            QVERIFY(k.telefon().isEmpty() || !pliki.contains(k.telefon().toUtf8()));
        }
        QVERIFY(!pliki.contains("Zawadzka"));

        // Bez klucza się nie wczyta, z kluczem wraca wszystko, także z kopii
        std::vector<Klient> po;
        QString blad;
        QVERIFY(!repozytorium.wczytajKlientow(po, &blad));
        QVERIFY(blad.contains("odszyfrować"));
        repozytorium.ustawSzyfr(*klucz.szyfr);
        QVERIFY(repozytorium.przywrocKopie(repozytorium.kopie().last(), &blad));
        QVERIFY2(repozytorium.wczytajKlientow(po, &blad), qPrintable(blad));
        QCOMPARE(po.size(), przed.size());
        QCOMPARE(po.front().pelneNazwisko(), przed.front().pelneNazwisko());
        QCOMPARE(po.front().telefon(), przed.front().telefon());

        // Następny start: ten sam klucz, pliki bez zmian
        const QByteArray klienci = zawartosc("klienci.txt");
        QCOMPARE(KluczDanych::przygotuj(sejf, m_folder->path()).szyfr->odcisk(), klucz.szyfr->odcisk());
        QCOMPARE(zawartosc("klienci.txt"), klienci);
    }

    // Program pracujący na zaszyfrowanych danych niczego nie zapisuje czytelnie
    void zapisyProgramu()
    {
        SejfTestowy sejf;
        const Szyfr szyfr = *KluczDanych::przygotuj(sejf, m_folder->path()).szyfr;
        RepozytoriumPlikowe repozytorium(m_folder->path(), DANE_PRZYKLADOWE);
        repozytorium.ustawSzyfr(szyfr);
        Zegar zegar;
        Wypozyczalnia wypozyczalnia(repozytorium, zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(wypozyczalnia.wczytaj(&blad), qPrintable(blad));
        KolejkaSync kolejka(m_folder->filePath("kolejka_sync.txt"), "ZAKOPANE");
        kolejka.ustawSzyfr(szyfr);
        QVERIFY(kolejka.wczytaj());
        wypozyczalnia.ustawKolejke(&kolejka);
        const auto wolna = std::find_if(wypozyczalnia.sprzet().begin(), wypozyczalnia.sprzet().end(), [](const auto& s) { return s->dostepny(); });
        const Klient& klient = wypozyczalnia.klienci().front();
        QVERIFY(wypozyczalnia.wypozycz(klient.id(), {(*wolna)->uid()}, 1));
        QVERIFY(!kolejka.pusta());
        QVERIFY(wypozyczalnia.zaplecze().ustawNotatke("Pani Malinowska dzwoniła"));
        const QByteArray pliki = wszystkiePliki();
        QVERIFY(!pliki.contains(klient.nazwisko().toUtf8()));
        QVERIFY(!pliki.contains(klient.telefon().toUtf8()));
        QVERIFY(!pliki.contains("Malinowska"));

        KolejkaSync druga(m_folder->filePath("kolejka_sync.txt"), "ZAKOPANE");
        QVERIFY(!druga.wczytaj());
        druga.ustawSzyfr(szyfr);
        QVERIFY(druga.wczytaj());
        QCOMPARE(druga.operacje().front().dane, kolejka.operacje().front().dane);
    }

    void nowyKomputer()
    {
        SejfTestowy stary;
        const Szyfr szyfr = *KluczDanych::przygotuj(stary, m_folder->path()).szyfr;

        SejfTestowy nowy;
        wpiszKody({});   // „Anuluj”
        KluczDanych::Wynik wynik = KluczDanych::przygotuj(nowy, m_folder->path());
        QVERIFY(!wynik.szyfr && !wynik.blad.isEmpty());
        QVERIFY(nowy.zawartosc.isEmpty());   // nowy klucz do starych danych byłby ich końcem

        wpiszKody({"literówka", Szyfr::losowy().kod(), szyfr.kod()});
        wynik = KluczDanych::przygotuj(nowy, m_folder->path());
        QVERIFY(wynik.szyfr && wynik.blad.isEmpty());
        QCOMPARE(nowy.zawartosc, szyfr.kod());

        SejfTestowy innyKlucz;
        innyKlucz.zawartosc = Szyfr::losowy().kod();
        wynik = KluczDanych::przygotuj(innyKlucz, m_folder->path(), false);   // bez okienek
        QVERIFY(!wynik.szyfr && !wynik.blad.isEmpty());
    }

    void popsutySejf()
    {
        SejfTestowy sejf;
        sejf.popsuty = true;
        const QByteArray przed = wszystkiePliki();
        const KluczDanych::Wynik wynik = KluczDanych::przygotuj(sejf, m_folder->path());
        QVERIFY(!wynik.szyfr && wynik.blad.isEmpty());
        QVERIFY(wynik.ostrzezenie.contains("NIE są szyfrowane"));
        QCOMPARE(wszystkiePliki(), przed);
    }
};

QTEST_MAIN(TestSzyfrowanie)
#include "test_szyfrowanie.moc"
