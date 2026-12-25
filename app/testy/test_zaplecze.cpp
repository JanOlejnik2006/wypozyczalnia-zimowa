// Testy zaplecza: odłożony sprzęt, serwis i przeglądy, zamknięcie dnia, notatka, pracownicy i role, cennik zmieniany
// w programie, kopie danych, rezerwacje przez telefon, raporty dla kierownika oraz okienka do tego.

#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <memory>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/siec_oddzialow.h"
#include "dokumenty/lista_wydan.h"
#include "gui/blokada.h"
#include "gui/ekran_wypozyczenie.h"
#include "gui/okno_cennika.h"
#include "gui/okno_inwentaryzacji.h"
#include "gui/okno_kalendarza.h"
#include "gui/okno_kierownika.h"
#include "gui/okno_logowania.h"
#include "gui/okno_pinu.h"
#include "gui/okno_pracownikow.h"
#include "gui/okno_odkladania.h"
#include "gui/okno_rezerwacji.h"
#include "gui/okno_serwisu.h"
#include "gui/okno_zmiany_stanu.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"
#include "raporty/raporty.h"

namespace {

const QString NARTY = "6CB3DC42";   // 170 cm
const QString NARTY_160 = "F2F0D56A";
const QString KASK = "D0AC75E7";    // M
const QString ANNA = "K000001";

}  // namespace

class TestZaplecze : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<Wypozyczalnia> m_w;

    Zaplecze& zaplecze() { return m_w->zaplecze(); }
    void wczytajOdNowa()
    {
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(m_w->wczytaj(&blad), qPrintable(blad));
        m_w->ustawPracownika("anna");
    }
    Rezerwacja rezerwacja(const QString& id, int od, const QJsonArray& pozycje, const QString& godzina = {}) const
    {
        const QDate dzien = m_zegar->dzis().addDays(od);
        Rezerwacja wynik;
        Rezerwacja::zJson({{"id", id}, {"oddzial", "ZAKOPANE"}, {"data_od", dzien.toString(Qt::ISODate)},
                           {"data_do", dzien.addDays(2).toString(Qt::ISODate)}, {"pozycje", pozycje}, {"taryfa", "dzienna"}, {"cena", 100},
                           {"kaucja", 300}, {"status", "nowa"}, {"godzina", godzina}, {"klient_imie", "Ewa"}, {"klient_nazwisko", "Zając"},
                           {"klient_telefon", "700800900"}}, wynik);
        return wynik;
    }
    static QJsonObject rzecz(const QString& rodzaj, const QString& rozmiar) { return {{"rodzaj", rodzaj}, {"rozmiar", rozmiar}}; }
    static QPushButton* przycisk(const QWidget& okno, const QString& poczatek)
    {
        for (QPushButton* p : okno.findChildren<QPushButton*>()) {
            if (p->text().startsWith(poczatek)) return p;
        }
        return nullptr;
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        for (const QString plik : {"pracownicy.txt", "oddzialy.txt", "komplety.txt", "naprawy.txt", "zasady.txt"}) {
            QVERIFY(QFile::copy(QString(DANE_PRZYKLADOWE) + "/" + plik, m_folder->filePath(plik)));
        }
        QVERIFY(m_repozytorium->przygotuj());
        m_zegar = std::make_unique<Zegar>();
        wczytajOdNowa();
    }

    // Odłożona sztuka czeka na swoją rezerwację: innemu się jej nie wyda, a przy wydaniu sama jest na liście
    void odlozone()
    {
        const Rezerwacja r = rezerwacja("R-1", 0, {rzecz("narty", "170"), rzecz("kask", "M")}, "10:30:00");
        QCOMPARE(r.godzina(), QTime(10, 30));
        m_w->ustawRezerwacje({r});

        OknoOdkladania okno(*m_w, r);
        QVERIFY(okno.przyjmijSkan(NARTY_160));   // nie ten rozmiar
        QVERIFY(zaplecze().odlozone("R-1").isEmpty());
        QVERIFY(okno.przyjmijSkan(NARTY));
        QCOMPARE(zaplecze().dlaKogo(NARTY), QString("R-1"));
        QVERIFY(!zaplecze().odloz(NARTY, "R-2"));

        EkranWypozyczenie ekran(*m_w);
        ekran.obsluzTag(NARTY);
        QVERIFY(ekran.pusty());
        ekran.zacznijRezerwacje(r);
        const QList<QTableWidget*> tabele = ekran.findChildren<QTableWidget*>();
        QVERIFY(std::any_of(tabele.begin(), tabele.end(), [](const QTableWidget* t) { return t->rowCount() == 1 && t->item(0, 0)->text() == NARTY; }));
        QVERIFY(ListaWydan::html(*m_w, m_zegar->dzis()).contains("☑ Narty 170 cm"));
        QVERIFY(ListaWydan::html(*m_w, m_zegar->dzis()).contains("10:30"));
        QVERIFY(ListaWydan::html(*m_w, m_zegar->dzis()).contains("1 × Kask M"));

        // Po ponownym uruchomieniu dalej odłożona; po odwołaniu rezerwacji wolna
        wczytajOdNowa();
        QCOMPARE(zaplecze().dlaKogo(NARTY), QString());
        m_w->ustawRezerwacje({r});
        QCOMPARE(zaplecze().dlaKogo(NARTY), QString("R-1"));
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        QCOMPARE(zaplecze().dlaKogo(NARTY), QString());
    }

    void wolneWDniach()
    {
        const Rezerwacja::Pozycja narty{"narty", "170"};
        QVERIFY(m_w->rodzajeIRozmiary().contains(narty));
        const int wszystkie = m_w->wolneWDniach(narty, m_zegar->dzis(), 1).first();
        QVERIFY(wszystkie > 0);
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 2));   // wolne dopiero trzeciego dnia
        m_w->ustawRezerwacje({rezerwacja("R-1", 4, {rzecz("narty", "170")})});   // dni 4–6
        const QList<int> dni = m_w->wolneWDniach(narty, m_zegar->dzis(), 8);
        QCOMPARE(dni[0], wszystkie - 1);
        QCOMPARE(dni[2], wszystkie - 1);
        QCOMPARE(dni[3], wszystkie);
        QCOMPARE(dni[4], wszystkie - 1);
        QCOMPARE(dni[6], wszystkie - 1);
        QCOMPARE(dni[7], wszystkie);
        QCOMPARE(m_w->wolneWDniach(narty, m_zegar->dzis().addDays(4), 1, "R-1").first(), wszystkie);
        OknoKalendarza kalendarz(*m_w);
        QCOMPARE(kalendarz.findChild<QTableWidget*>()->rowCount(), int(m_w->rodzajeIRozmiary().size()));
    }

    void rezerwacjaPrzezTelefon()
    {
        QTcpServer udawany;
        QVERIFY(udawany.listen(QHostAddress::LocalHost));
        QByteArray kod = "201";
        QByteArray odpowiedz = "[{\"id\":\"R-7\"}]";
        QString zapytanie;
        QJsonObject tresc;
        connect(&udawany, &QTcpServer::newConnection, &udawany, [&] {
            QTcpSocket* gniazdo = udawany.nextPendingConnection();
            connect(gniazdo, &QTcpSocket::readyRead, gniazdo, [&, gniazdo] {
                const QByteArray dane = gniazdo->readAll();
                zapytanie = QUrl::fromPercentEncoding(dane.left(dane.indexOf(" HTTP/")));
                tresc = QJsonDocument::fromJson(dane.mid(dane.indexOf("\r\n\r\n") + 4)).object();
                gniazdo->write("HTTP/1.1 " + kod + " x\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                               + QByteArray::number(odpowiedz.size()) + "\r\n\r\n" + odpowiedz);
                gniazdo->disconnectFromHost();
            });
        });
        KolejkaSync kolejka(m_folder->filePath("kolejka_sync.txt"), "ZAKOPANE");
        SiecOddzialow siec(QString("http://127.0.0.1:%1").arg(udawany.serverPort()), "sb_secret_test", *m_w, kolejka);

        OknoRezerwacji okno(*m_w);
        QPushButton* zapisz = przycisk(okno, "Zarezerwuj");
        QVERIFY(!zapisz->isEnabled());
        const QList<QLineEdit*> pola = okno.findChildren<QLineEdit*>();
        Q_UNUSED(pola);
        const QDate od = m_zegar->dzis().addDays(1);
        const Rezerwacja::Dane dane{Klient(QString(), "Jan", "Dzwoniący", "600700801"), od, od.addDays(3), QTime(9, 30), {{"narty", "170"}, {"kask", "M"}}};
        QString id, blad = "-";
        const auto wynik = [&](const QString& i, const QString& b) { id = i; blad = b; };
        siec.dodajRezerwacje(dane, this, wynik);
        QTRY_COMPARE(blad, QString());
        QCOMPARE(id, QString("R-7"));
        QCOMPARE(zapytanie, QString("POST /rest/v1/rezerwacje?select=id"));
        QCOMPARE(tresc["klient_nazwisko"].toString(), QString("Dzwoniący"));
        QCOMPARE(tresc["godzina"].toString(), QString("09:30"));
        QVERIFY(!tresc.contains("konto"));
        QCOMPARE(tresc["cena"].toDouble(), Wypozyczalnia::wycenRezerwacje(dane.pozycje, m_w->cennik(), od, 3).cena);

        // Zmiana terminu tylko w rezerwacji, która jeszcze czeka
        const Rezerwacja stara = rezerwacja("R-7", 1, {rzecz("narty", "170")}, "09:30:00");
        kod = "200";
        blad = "-";
        siec.zmienRezerwacje(stara, {{}, od, od.addDays(1), QTime(), {{"narty", "170"}}}, this, wynik);
        QTRY_COMPARE(blad, QString());
        QCOMPARE(zapytanie, QString("PATCH /rest/v1/rezerwacje?select=id&status=eq.nowa&id=eq.R-7"));
        QVERIFY(tresc["godzina"].isNull());
        odpowiedz = "[]";
        siec.zmienRezerwacje(stara, dane, this, wynik);
        QTRY_VERIFY(blad.contains("nie czeka"));

        // Baza bez nowych kolumn
        kod = "400";
        odpowiedz = "{\"message\":\"Could not find the 'klient_imie' column of 'rezerwacje' in the schema cache\"}";
        siec.dodajRezerwacje(dane, this, wynik);
        QTRY_VERIFY(blad.contains("aktualizacja-1.7.0.sql"));
    }

    void zmianaRezerwacjiWOknie()
    {
        const Rezerwacja r = rezerwacja("R-1", 1, {rzecz("narty", "170")}, "10:15:00");   // godzina spoza listy co pół godziny
        m_w->ustawRezerwacje({r});
        OknoRezerwacji okno(*m_w, &r);
        const Rezerwacja::Dane dane = okno.dane();
        QCOMPARE(dane.od, r.dataOd());
        QCOMPARE(dane.doDnia, r.dataDo());
        QCOMPARE(dane.godzina, QTime(10, 15));
        QCOMPARE(dane.pozycje, r.pozycje());
        QVERIFY(przycisk(okno, "Zapisz zmiany")->isEnabled());   // własna rezerwacja nie zabiera sama sobie sprzętu
    }

    void serwisIPrzeglady()
    {
        QVERIFY(m_w->zmienStan(NARTY, StanSprzetu::WSerwisie));
        QVERIFY(zaplecze().dodajWpis(NARTY, "usterka", "krawędź; pęknięta"));
        QCOMPARE(zaplecze().usterka(NARTY), QString("krawędź, pęknięta"));
        wczytajOdNowa();
        QCOMPARE(zaplecze().usterka(NARTY), QString("krawędź, pęknięta"));
        OknoSerwisu okno(*m_w);
        QVERIFY(okno.findChildren<QTableWidget*>().first()->rowCount() > 0);
        QVERIFY(m_w->zmienStan(NARTY, StanSprzetu::Dostepny));
        QVERIFY(zaplecze().dodajWpis(NARTY, "naprawa", "sklejona"));
        QVERIFY(zaplecze().usterka(NARTY).isEmpty());
        QCOMPARE(zaplecze().wpisy(NARTY).size(), std::size_t(2));

        // Przegląd co 2 wypożyczenia
        Cennik cennik = m_w->cennik();
        Cennik::Zasady zasady = cennik.zasady();
        zasady.przegladCo = 2;
        cennik.ustawZasady(zasady);
        QVERIFY(m_w->zmienCennik(cennik));
        QVERIFY(zaplecze().dodajWpis(NARTY, "przeglad", ""));
        for (int i = 0; i < 2; ++i) {
            m_zegar->przesun(1);
            QVERIFY(!zaplecze().doPrzegladu().contains(NARTY));
            QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
            QVERIFY(m_w->zwroc(NARTY, false));
        }
        QCOMPARE(zaplecze().doPrzegladu().value(NARTY), 2);
        QVERIFY(zaplecze().dodajWpis(NARTY, "przeglad", ""));
        QVERIFY(!zaplecze().doPrzegladu().contains(NARTY));
    }

    void inwentaryzacja()
    {
        QSet<QString> spisane;
        {
            OknoInwentaryzacji okno(*m_w, spisane);
            QVERIFY(okno.brakujace().contains(NARTY));
            QVERIFY(okno.przyjmijSkan(NARTY));
            QVERIFY(!okno.brakujace().contains(NARTY));
            QVERIFY(okno.przyjmijSkan("AABBCCDD"));   // obca naklejka
        }
        QVERIFY(m_w->zmienStan(KASK, StanSprzetu::Zgubiony));
        OknoInwentaryzacji okno(*m_w, spisane);   // po powrocie pamięta zeskanowane
        QVERIFY(!okno.brakujace().contains(NARTY));
        QVERIFY(!okno.brakujace().contains(KASK));
        QVERIFY(okno.przyjmijSkan(KASK));   // znalazł się
        QVERIFY(okno.raport().contains("NIE ZGADZA SIĘ (2)"));
        QVERIFY(okno.raport().contains(NARTY_160));
    }

    void stanWieluSztuk()
    {
        QVERIFY(m_w->wypozycz(ANNA, {KASK}, 1));
        OknoZmianyStanu okno(*m_w, {StanSprzetu::WSerwisie});
        for (const QString& uid : {NARTY, NARTY_160, NARTY, KASK}) QVERIFY(okno.przyjmijSkan(uid));   // drugi raz i wypożyczony odpadają
        przycisk(okno, "Zmień stan (2")->click();
        QCOMPARE(okno.zmienione(), 2);
        QCOMPARE(m_w->znajdzSprzet(NARTY_160)->stan(), StanSprzetu::WSerwisie);
        QCOMPARE(m_w->znajdzSprzet(KASK)->stan(), StanSprzetu::Wypozyczony);
    }

    void zamkniecieDnia()
    {
        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1, &id));
        const Zaplecze::Kasa przed = zaplecze().doZamkniecia();
        QVERIFY(m_w->dodajPlatnosc(id, 360.0, FormaPlatnosci::Gotowka, "wypożyczenie"));
        QVERIFY(m_w->dodajPlatnosc(id, -100.0, FormaPlatnosci::Gotowka, "zwrot"));
        QVERIFY(m_w->dodajPlatnosc(id, 50.0, FormaPlatnosci::Karta, "przedłużenie"));
        const Zaplecze::Kasa kasa = zaplecze().doZamkniecia();
        QCOMPARE(kasa.gotowka - przed.gotowka, 260.0);
        QCOMPARE(kasa.karta - przed.karta, 50.0);
        QVERIFY(zaplecze().zamknijDzien(200.0, 450.0 + przed.gotowka));
        QCOMPARE(zaplecze().zamkniecia().back().roznica(), -10.0);

        wczytajOdNowa();
        QCOMPARE(zaplecze().zamkniecia().back().roznica(), -10.0);
        QCOMPARE(zaplecze().doZamkniecia().gotowka, 0.0);   // już rozliczone
        QCOMPARE(zaplecze().doZamkniecia().naStart, 200.0);
        m_zegar->przesun(1);
        QVERIFY(m_w->dodajPlatnosc(id, 20.0, FormaPlatnosci::Gotowka, "przedłużenie"));
        QCOMPARE(zaplecze().doZamkniecia().gotowka, 20.0);
        QVERIFY(RaportKasy().tekst(*m_w).contains("-10.00"));
    }

    void notatka()
    {
        QVERIFY(zaplecze().ustawNotatke("# Pan Nowak; odbierze jutro\n\nklucz w szufladzie"));
        wczytajOdNowa();
        QCOMPARE(zaplecze().notatka().tekst, QString("# Pan Nowak, odbierze jutro\n\nklucz w szufladzie"));
        QCOMPARE(zaplecze().notatka().pracownik, QString("anna"));
        QVERIFY(zaplecze().ustawNotatke(""));
        wczytajOdNowa();
        QVERIFY(zaplecze().notatka().tekst.isEmpty());
    }

    void pracownicyIRole()
    {
        QVERIFY(zaplecze().kierownik());
        m_w->ustawPracownika("marek");
        QVERIFY(!zaplecze().kierownik());
        std::vector<Pracownik> lista = zaplecze().pracownicy();
        lista.emplace_back("ola", "Ola", "Śnieżna", Pracownik::skrot("ola", "4321"));
        // Zwykły pracownik nie doda, nie zmieni i nie usunie nikogo ani nie zrobi z siebie kierownika
        const std::vector<Pracownik> dotad = zaplecze().pracownicy();
        const Pracownik awans("marek", "Marek", "Halny", dotad[1].skrotPin(), Pracownik::Rola::Kierownik);
        QString blad;
        QVERIFY(!zaplecze().zmienPracownikow(lista, &blad));
        QVERIFY(blad.contains("tylko kierownik"));
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], awans}));
        QVERIFY(!zaplecze().zmienPracownikow({awans}));
        QVERIFY(!zaplecze().ustawKierownika(awans));
        QVERIFY(!zaplecze().ustawPin("anna", "", "5802"));   // cudzy PIN
        QVERIFY(!zaplecze().ustawPin("anna", "2222", "5802"));
        wczytajOdNowa();
        QCOMPARE(zaplecze().pracownicy().size(), std::size_t(2));
        QVERIFY(!zaplecze().pracownicy()[1].kierownik());
        QVERIFY(zaplecze().pracownicy()[0].pinPoprawny("1111"));

        QVERIFY(zaplecze().zmienPracownikow(lista));   // anna jest kierownikiem
        QVERIFY(!zaplecze().zmienPracownikow({lista[1]}));   // bez kierownika
        QVERIFY(!zaplecze().zmienPracownikow({awans, lista[2]}));   // bez zalogowanego
        QVERIFY(!zaplecze().zmienPracownikow({}));
        wczytajOdNowa();
        QCOMPARE(zaplecze().pracownicy().size(), std::size_t(3));
        QCOMPARE(zaplecze().nazwaPracownika("ola"), QString("Ola Śnieżna"));

        // PIN, który ma tylko jedna osoba, wystarczy; blokada nie znika po Escape
        OknoLogowania okno(zaplecze().pracownicy(), "anna", nullptr, OknoLogowania::Rodzaj::Blokada);
        okno.open();
        okno.reject();
        QVERIFY(okno.isVisible());
        okno.findChild<QLineEdit*>()->setText("9999");
        przycisk(okno, "Zaloguj")->click();
        QVERIFY(okno.isVisible());
        okno.findChild<QLineEdit*>()->setText("4321");
        przycisk(okno, "Zaloguj")->click();
        QCOMPARE(okno.result(), int(QDialog::Accepted));
        QCOMPARE(okno.pracownik().login(), QString("ola"));

        // Stary plik bez kolumny z rolą: nikt nie ma uprawnień, dopóki nie ustawi się kierownika
        QFile plik(m_folder->filePath("pracownicy.txt"));
        QVERIFY(plik.open(QIODevice::WriteOnly));
        plik.write(("marek;Marek;Halny;" + Pracownik::skrot("marek", "1") + "\n").toUtf8());
        plik.close();
        wczytajOdNowa();
        m_w->ustawPracownika("marek");
        QVERIFY(!zaplecze().kierownik());
        QVERIFY(!zaplecze().jestKierownik());

        // Okno ustawiania: łatwy PIN i literówka nie przechodzą
        m_w->ustawPracownika({});
        OknoKierownika ustaw(zaplecze());
        ustaw.open();
        QList<QLineEdit*> hasla;
        for (QLineEdit* pole : ustaw.findChildren<QLineEdit*>()) {
            if (pole->echoMode() == QLineEdit::Password) hasla << pole;
        }
        QCOMPARE(hasla.size(), 2);
        for (const auto& [pin, powtorzony] : {std::pair<QString, QString>{"1111", "1111"}, {"58", "58"}, {"5802", "5803"}}) {
            hasla[0]->setText(pin);
            hasla[1]->setText(powtorzony);
            przycisk(ustaw, "Zapisz")->click();
            QVERIFY(ustaw.isVisible());
            QVERIFY(!zaplecze().jestKierownik());
        }
        hasla[1]->setText("5802");
        przycisk(ustaw, "Zapisz")->click();
        QCOMPARE(ustaw.result(), int(QDialog::Accepted));
        wczytajOdNowa();
        QVERIFY(!zaplecze().kierownik());   // anna, której nie ma na liście
        m_w->ustawPracownika("marek");
        QVERIFY(zaplecze().kierownik());
        QVERIFY(zaplecze().pracownicy()[0].pinPoprawny("5802"));
    }

    // Kierownik zmienia pracowników i role, ale nie konta administratorów
    void administrator()
    {
        using Rola = Pracownik::Rola;
        const std::vector<Pracownik> dotad = zaplecze().pracownicy();   // anna – kierownik, marek
        const auto z = [](const Pracownik& p, Rola rola) { return Pracownik(p.login(), p.imie(), p.nazwisko(), p.skrotPin(), rola); };
        const Pracownik szef("szef", "", "Administrator", Pracownik::skrot("szef", "5802"), Rola::Administrator);
        const Pracownik ola("ola", "Ola", "Śnieżna", QString());

        // Pierwszego administratora wyznacza kierownik, zwykły pracownik nie
        m_w->ustawPracownika("marek");
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], z(dotad[1], Rola::Administrator)}));
        QVERIFY(!zaplecze().ustawKierownika(szef));
        m_w->ustawPracownika("anna");
        QVERIFY(zaplecze().pelneUprawnienia());
        QVERIFY(zaplecze().zmienPracownikow({dotad[0], dotad[1], szef}));
        wczytajOdNowa();
        QVERIFY(zaplecze().pracownicy()[2].administrator());

        // Potem kierownik dodaje, usuwa i zmienia role, ale nie rusza administratorów
        QVERIFY(zaplecze().kierownik() && !zaplecze().pelneUprawnienia());
        QVERIFY(zaplecze().zmienPracownikow({dotad[0], dotad[1], szef, ola}));
        QVERIFY(zaplecze().zmienPracownikow({dotad[0], dotad[1], szef}));
        QString blad;
        QVERIFY(!zaplecze().zmienPracownikow({z(dotad[0], Rola::Administrator), dotad[1], szef}, &blad));
        QVERIFY(blad.contains("tylko administrator"));
        QVERIFY(zaplecze().zmienPracownikow({dotad[0], z(dotad[1], Rola::Kierownik), szef}));
        QVERIFY(zaplecze().zmienPracownikow({dotad[0], dotad[1], szef}));
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], z(dotad[1], Rola::Administrator), szef}));
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], dotad[1]}));
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], dotad[1], z(szef, Rola::Pracownik)}));
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], dotad[1], Pracownik("szef", "", "Administrator", Pracownik::skrot("szef", "9071"), Rola::Administrator)}));

        // Administrator może wszystko, ale choć jeden musi zostać
        m_w->ustawPracownika("szef");
        QVERIFY(zaplecze().kierownik() && zaplecze().pelneUprawnienia());
        QVERIFY(!zaplecze().zmienPracownikow({dotad[0], dotad[1], z(szef, Rola::Kierownik)}));
        QVERIFY(zaplecze().ustawPin("szef", "5802", "9071"));
        QVERIFY(zaplecze().pracownicy()[2].administrator());   // zmiana PIN-u nie rusza roli
        QVERIFY(zaplecze().zmienPracownikow({z(dotad[0], Rola::Pracownik), z(dotad[1], Rola::Kierownik), zaplecze().pracownicy()[2]}));
        wczytajOdNowa();
        QVERIFY(!zaplecze().kierownik());   // anna straciła rolę
    }

    // Kierownik nie wpisuje PIN-u nowej osobie, a pełnych uprawnień nie da kontu bez PIN-u
    void dodawaniePracownika()
    {
        OknoPracownikow okno(zaplecze());
        okno.show();
        bool sprawdzone = false;
        QTimer::singleShot(0, &okno, [&] {
            auto* formularz = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            QVERIFY(formularz);
            const QList<QLineEdit*> pola = formularz->findChildren<QLineEdit*>();
            sprawdzone = pola.size() == 3;
            for (int i = 0; i < pola.size(); ++i) pola[i]->setText(QStringList{"Ola", "Śnieżna", "ola"}.value(i));
            przycisk(*formularz, "Zapisz")->click();
            if (formularz->isVisible()) formularz->reject();
        });
        przycisk(okno, "Dodaj")->click();
        QVERIFY(sprawdzone);
        wczytajOdNowa();
        QCOMPARE(zaplecze().pracownicy().size(), std::size_t(3));
        QVERIFY(!zaplecze().pracownicy()[2].maPin() && !zaplecze().pracownicy()[2].kierownik());
    }

    // Administrator za jednym razem: rola w formularzu, potem ta osoba od razu ustawia PIN
    void dodawanieAdministratora()
    {
        for (const bool ustawi : {false, true}) {
            OknoPracownikow okno(zaplecze());
            okno.show();
            int krok = 0;
            QTimer klikacz;
            connect(&klikacz, &QTimer::timeout, &okno, [&] {
                QWidget* okienko = QApplication::activeModalWidget();
                if (!okienko) return;
                if (auto* pytanie = qobject_cast<QMessageBox*>(okienko)) {
                    pytanie->accept();
                } else if (auto* pin = qobject_cast<OknoPinu*>(okienko)) {
                    QVERIFY(!zaplecze().pracownicy().back().kierownik());   // bez PIN-u nie ma jeszcze roli
                    ++krok;
                    if (!ustawi) {
                        pin->reject();
                        return;
                    }
                    const QList<QLineEdit*> pola = pin->findChildren<QLineEdit*>();
                    for (int i : {1, 2}) pola[i]->setText("5802");
                    przycisk(*pin, "Zapisz")->click();
                } else {
                    ++krok;
                    const QList<QLineEdit*> pola = okienko->findChildren<QLineEdit*>();
                    for (int i = 0; i < pola.size(); ++i) pola[i]->setText(QStringList{"", "Administrator", "admin"}.value(i));
                    auto* rola = okienko->findChild<QComboBox*>();
                    rola->setCurrentIndex(rola->findText("administrator"));
                    przycisk(*okienko, "Zapisz")->click();
                }
            });
            klikacz.start(5);
            if (ustawi) {   // drugie podejście: konto już jest, tylko bez PIN-u
                okno.findChild<QTableWidget*>()->setCurrentCell(2, 0);
                przycisk(okno, "Zmień")->click();
            } else {
                przycisk(okno, "Dodaj")->click();
            }
            klikacz.stop();
            QCOMPARE(krok, 2);
            wczytajOdNowa();
            QCOMPARE(zaplecze().pracownicy().size(), std::size_t(3));
            QCOMPARE(zaplecze().pracownicy()[2].administrator(), ustawi);
            QCOMPARE(zaplecze().pracownicy()[2].pinPoprawny("5802"), ustawi);
        }
        QVERIFY(!zaplecze().pelneUprawnienia());   // anna jest dalej tylko kierownikiem
        m_w->ustawPracownika("admin");
        QVERIFY(zaplecze().pelneUprawnienia());
    }

    void pierwszeLogowanie()
    {
        std::vector<Pracownik> lista = zaplecze().pracownicy();
        lista.emplace_back("ola", "Ola", "Śnieżna", QString(), Pracownik::Rola::Kierownik);
        QVERIFY(!zaplecze().zmienPracownikow(lista));   // kierownik bez PIN-u: wszedłby na niego każdy
        lista.back() = Pracownik("ola", "Ola", "Śnieżna", QString());
        QVERIFY(zaplecze().zmienPracownikow(lista));
        wczytajOdNowa();
        QVERIFY(!zaplecze().pracownicy()[2].maPin());

        // Blokady nie zdejmie się kontem bez PIN-u
        OknoLogowania zablokowane(zaplecze().pracownicy(), "ola", nullptr, OknoLogowania::Rodzaj::Blokada);
        zablokowane.open();
        przycisk(zablokowane, "Zaloguj")->click();
        QVERIFY(zablokowane.isVisible());

        // Bez PIN-u wchodzi tylko nowa osoba
        OknoLogowania okno(zaplecze().pracownicy(), "marek");
        okno.open();
        przycisk(okno, "Zaloguj")->click();
        QVERIFY(okno.isVisible());
        okno.findChild<QComboBox*>()->setCurrentIndex(2);
        przycisk(okno, "Zaloguj")->click();
        QCOMPARE(okno.result(), int(QDialog::Accepted));
        QCOMPARE(okno.pracownik().login(), QString("ola"));
        QVERIFY(okno.pin().isEmpty());

        const auto wpisz = [](OknoPinu& pin, const QStringList& teksty) {
            const QList<QLineEdit*> pola = pin.findChildren<QLineEdit*>();
            for (int i = 0; i < 3; ++i) pola[i]->setText(teksty[i]);
            przycisk(pin, "Zapisz")->click();
            return pin.result() == QDialog::Accepted;
        };
        OknoPinu pierwszy(zaplecze(), okno.pracownik(), okno.pin());
        pierwszy.open();
        QVERIFY(!wpisz(pierwszy, {"", "1111", "1111"}));
        QVERIFY(!wpisz(pierwszy, {"", "5802", "5803"}));
        QVERIFY(wpisz(pierwszy, {"", "5802", "5802"}));
        wczytajOdNowa();
        QVERIFY(zaplecze().pracownicy()[2].pinPoprawny("5802"));

        // Później zmiana wymaga obecnego PIN-u, a pusty już nie wystarcza
        QVERIFY(!zaplecze().ustawPin("ola", "", "9071"));
        OknoPinu zmiana(zaplecze(), zaplecze().pracownicy()[2], {});
        zmiana.open();
        // Podgląd odsłania nowy PIN, a obecnego nie
        const QList<QLineEdit*> pola = zmiana.findChildren<QLineEdit*>();
        auto* pokaz = zmiana.findChild<QCheckBox*>();
        for (const bool widac : {true, false}) {
            pokaz->setChecked(widac);
            QCOMPARE(pola[0]->echoMode(), QLineEdit::Password);
            for (int i : {1, 2}) QCOMPARE(pola[i]->echoMode(), widac ? QLineEdit::Normal : QLineEdit::Password);
        }
        QVERIFY(!wpisz(zmiana, {"0001", "9071", "9071"}));
        QVERIFY(wpisz(zmiana, {"5802", "9071", "9071"}));
        QVERIFY(zaplecze().pracownicy()[2].pinPoprawny("9071"));

        // Łatwy PIN kierownika: po zalogowaniu samym PIN-em okno zna go i pozwala zmienić
        OknoLogowania szef(zaplecze().pracownicy(), "marek");
        szef.open();
        szef.findChild<QLineEdit*>()->setText("1111");
        przycisk(szef, "Zaloguj")->click();
        QCOMPARE(szef.pracownik().login(), QString("anna"));
        QCOMPARE(szef.pin(), QString("1111"));
        QVERIFY(szef.pracownik().maLatwyPin());
        QVERIFY(zaplecze().ustawPin("anna", szef.pin(), "6413"));
        QVERIFY(zaplecze().kierownik());
    }

    void nowyKierownikPrzyStarcie()
    {
        std::vector<Pracownik> lista = zaplecze().pracownicy();
        QVERIFY(lista[0].kierownik() && lista[0].maLatwyPin());   // przykładowa anna 1111
        QFile plik(m_folder->filePath("pracownicy.txt"));
        QVERIFY(plik.open(QIODevice::WriteOnly));
        plik.write(("anna;Anna;Zawadzka;" + lista[0].skrotPin() + "\n").toUtf8());
        plik.close();
        wczytajOdNowa();
        m_w->ustawPracownika("dawny");   // jak po powrocie do kopii, w której go jeszcze nie było
        OknoKierownika ustaw(zaplecze());
        ustaw.open();
        auto* kto = ustaw.findChild<QComboBox*>();
        kto->setCurrentIndex(kto->count() - 1);   // nowa osoba
        const QList<QLineEdit*> pola = ustaw.findChildren<QLineEdit*>();
        QCOMPARE(pola.size(), 5);
        for (int i = 0; i < 5; ++i) pola[i]->setText(QStringList{"Jan", "Serwis", "anna", "5802", "5802"}[i]);
        przycisk(ustaw, "Zapisz")->click();
        QVERIFY(ustaw.isVisible());   // login zajęty
        pola[2]->setText("serwis");
        przycisk(ustaw, "Zapisz")->click();
        QCOMPARE(ustaw.result(), int(QDialog::Accepted));
        wczytajOdNowa();
        QVERIFY(!zaplecze().kierownik());   // anna dalej jest zwykłym pracownikiem
        m_w->ustawPracownika("serwis");
        QVERIFY(zaplecze().kierownik() && zaplecze().pelneUprawnienia());
    }

    void blokada()
    {
        qint64 czas = 0;
        Blokada blokada([&czas] { return czas; });
        QSignalSpy sygnal(&blokada, &Blokada::bezczynnosc);
        QTest::qWait(30);
        blokada.sprawdz();
        QCOMPARE(sygnal.size(), 0);   // 0 = wyłączona
        czas = 20;
        blokada.sprawdz();
        QCOMPARE(sygnal.size(), 1);
        QTest::qWait(30);
        QLineEdit pole;
        QTest::keyClick(&pole, Qt::Key_A);
        blokada.sprawdz();
        QCOMPARE(sygnal.size(), 1);
    }

    void cennikWOknie()
    {
        const Cennik przed = m_w->cennik();
        const Oddzial oddzial = zaplecze().oddzial();
        {
            OknoCennika okno(*m_w);
            przycisk(okno, "Zapisz")->click();
        }
        // Zapis bez zmian niczego nie gubi
        wczytajOdNowa();
        const Cennik po = m_w->cennik();
        QCOMPARE(po.typy(), przed.typy());
        QCOMPARE(po.stawka("narty").cenaTydzien, przed.stawka("narty").cenaTydzien);
        QCOMPARE(po.komplety().size(), przed.komplety().size());
        QCOMPARE(po.naprawy().size(), przed.naprawy().size());
        QCOMPARE(po.zasady().stalyKlientOd, przed.zasady().stalyKlientOd);
        QCOMPARE(po.oplaty().zamowienie, przed.oplaty().zamowienie);
        for (int d = 0; d < 400; ++d) {
            const QDate dzien = m_zegar->dzis().addDays(d);
            QCOMPARE(zaplecze().oddzial().godziny(dzien).otwarcie, oddzial.godziny(dzien).otwarcie);
            QCOMPARE(zaplecze().oddzial().godziny(dzien).zamkniecie, oddzial.godziny(dzien).zamkniecie);
        }
        QCOMPARE(zaplecze().oddzial().szerokosc(), oddzial.szerokosc());
        std::vector<Oddzial> wszystkie;
        QVERIFY(m_repozytorium->wczytajOddzialy(wszystkie));
        QVERIFY(wszystkie.size() > 1);

        // Nowa cena z przecinkiem działa od razu
        OknoCennika okno(*m_w);
        const QList<QTableWidget*> tabele = okno.findChildren<QTableWidget*>();   // kolejność w Qt zależy od otwartej zakładki
        QTableWidget* stawki = *std::find_if(tabele.begin(), tabele.end(), [](const QTableWidget* t) { return t->columnCount() == 9; });
        const int narty = int(m_w->cennik().typy().indexOf("narty"));
        stawki->item(narty, 1)->setText("65,50");
        przycisk(okno, "Zapisz")->click();
        QCOMPARE(m_w->cennik().stawka("narty").cenaDzien, 65.5);
    }

    void przywracanieKopii()
    {
        QVERIFY(m_repozytorium->zrobKopie(m_zegar->dzis()));
        QFile kolejka(m_folder->filePath("kolejka_sync.txt"));
        QVERIFY(kolejka.open(QIODevice::WriteOnly));
        kolejka.write("czeka\n");
        kolejka.close();
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        const std::size_t ile = m_w->wypozyczenia().size();
        const QStringList kopie = m_repozytorium->kopie();
        QCOMPARE(kopie.size(), 1);
        QVERIFY(!m_repozytorium->przywrocKopie("../.."));

        QString blad;
        QVERIFY2(m_repozytorium->przywrocKopie(kopie.first(), &blad), qPrintable(blad));
        QVERIFY(m_w->wczytaj());
        QCOMPARE(m_w->wypozyczenia().size(), ile - 1);
        QVERIFY(m_w->znajdzSprzet(NARTY)->dostepny());
        QVERIFY(kolejka.open(QIODevice::ReadOnly));
        QCOMPARE(kolejka.readAll(), QByteArray("czeka\n"));

        // Pomyłka: powrót do danych sprzed przywrócenia
        const QStringList przed = m_repozytorium->kopie().filter("przed");
        QCOMPARE(przed.size(), 1);
        QTest::qWait(1100);   // nazwa kopii ma dokładność do sekundy
        QVERIFY(m_repozytorium->przywrocKopie(przed.first()));
        QVERIFY(m_w->wczytaj());
        QCOMPARE(m_w->wypozyczenia().size(), ile);

        // Stare kopie „przed…” znikają tak samo jak codzienne
        QVERIFY(m_repozytorium->zrobKopie(m_zegar->dzis().addDays(RepozytoriumPlikowe::DNI_KOPII + 1)));
        QCOMPARE(m_repozytorium->kopie().size(), 1);
    }

    void raporty()
    {
        const QDate dzis = m_zegar->dzis();
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 2));
        RaportNieuzywanych nieuzywane;
        nieuzywane.ustawOkres(dzis, dzis);
        QVERIFY(!nieuzywane.tekst(*m_w).contains(NARTY));
        QVERIFY(nieuzywane.tekst(*m_w).contains(NARTY_160));

        RaportBrakow braki;
        braki.ustawOkres(dzis, dzis);
        const auto wiersze = braki.wiersze(*m_w);
        const auto narty = std::find_if(wiersze.begin(), wiersze.end(), [](const Raport::Wiersz& w) { return w.komorki()[0] == "Narty 170 cm"; });
        QVERIFY(narty != wiersze.end());
        QCOMPARE(narty->komorki()[2], narty->komorki()[1] == "1" ? QString("1") : QString("0"));

        RaportPracownikow pracownicy;
        pracownicy.ustawOkres(dzis, dzis);
        QVERIFY(pracownicy.tekst(*m_w).contains("Anna Zawadzka"));

        RaportPrzychodu przychod;
        przychod.ustawOkres(dzis, dzis);
        QCOMPARE(przychod.wykres(*m_w).size(), std::size_t(1));
        QVERIFY(przychod.wykres(*m_w)[0].wartosc > 0);
        QVERIFY(przychod.podsumowanie(*m_w).last().startsWith("Poprzednio (" + dzis.addDays(-7).toString("dd.MM") + ")"));
        przychod.ustawOkres(dzis.addDays(-59), dzis);
        const auto tygodnie = przychod.wykres(*m_w);
        QVERIFY(tygodnie.size() >= 9 && tygodnie.size() <= 10);
        double suma = 0.0;
        for (const Raport::Slupek& s : tygodnie) suma += s.wartosc;
        double zTabeli = 0.0;
        for (const Raport::Wiersz& w : przychod.wiersze(*m_w)) zTabeli += w.komorki().last().toDouble();
        QCOMPARE(suma, zTabeli);
    }
};

QTEST_MAIN(TestZaplecze)
#include "test_zaplecze.moc"
