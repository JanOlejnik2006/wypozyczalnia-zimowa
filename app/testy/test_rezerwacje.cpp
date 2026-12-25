// Testy rezerwacji i kont ze strony WWW po stronie aplikacji: klient z konta w bazie klientów, cena z rezerwacji,
// ostrzeżenia o odłożonym sprzęcie i zapytania do serwera (udawanego, na tym samym komputerze).

#include <QtTest>

#include <QJsonArray>
#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <memory>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/siec_oddzialow.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const QString NARTY_170 = "6CB3DC42";
const QString NARTY_160 = "F2F0D56A";
const QString KASK_M = "D0AC75E7";
const QString ANNA = "K000001";
const QString KONTO = "11111111-2222-3333-4444-555555555555";

}  // namespace

class TestRezerwacje : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<KolejkaSync> m_kolejka;
    std::unique_ptr<Wypozyczalnia> m_w;

    static Klient konto(const QString& imie, const QString& nazwisko, const QString& telefon, const QString& id = KONTO)
    {
        Klient klient(QString(), imie, nazwisko, telefon);
        klient.ustawKonto(id);
        return klient;
    }

    // Wiersz z serwera: rezerwacja od dziś + od, na tyle dni; pozycje "narty 170, kask M"
    QJsonObject wiersz(int numer, int od, int dni, const QString& pozycje, double cena = 100.0, double kaucja = 300.0) const
    {
        QJsonArray lista;
        for (const QString& p : pozycje.split(", ")) {
            lista.append(QJsonObject{{"rodzaj", p.section(' ', 0, 0)}, {"rozmiar", p.section(' ', 1)}});
        }
        const QDate odbior = m_zegar->dzis().addDays(od);
        return {{"id", QString("R-%1").arg(100000 + numer)}, {"konto", KONTO}, {"oddzial", "ZAKOPANE"},
                {"data_od", odbior.toString(Qt::ISODate)}, {"data_do", odbior.addDays(dni).toString(Qt::ISODate)},
                {"pozycje", lista}, {"taryfa", "dzienna"}, {"cena", cena}, {"kaucja", kaucja}, {"status", "nowa"},
                {"konta", QJsonObject{{"imie", "Ewa"}, {"nazwisko", "Zając"}, {"telefon", "700 800 900"}}}};
    }
    static Rezerwacja rezerwacja(const QJsonObject& wiersz)
    {
        Rezerwacja wynik;
        return Rezerwacja::zJson(wiersz, wynik) ? wynik : Rezerwacja();
    }
    QJsonObject ostatnie() const { return m_kolejka->operacje().back().dane["wypozyczenie"].toObject(); }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        QVERIFY(m_folder->isValid());
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        QVERIFY(m_repozytorium->przygotuj());
        m_zegar = std::make_unique<Zegar>();
        m_kolejka = std::make_unique<KolejkaSync>(m_folder->filePath("kolejka_sync.txt"), "ZAKOPANE");
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QVERIFY(m_w->wczytaj());
        m_w->ustawKolejke(m_kolejka.get());
    }

    // ------------------------------------------------------------------ konto w bazie klientów

    void klientZKonta()
    {
        const std::size_t ilu = m_w->klienci().size();
        QString id;

        // Klientka, która dotąd wypożyczała bez konta – bez drugiego wpisu
        QVERIFY(m_w->klientZKonta(konto("Anna", "nowak", "+48 600-100-200"), &id));
        QCOMPARE(id, ANNA);
        QCOMPARE(m_w->klienci().size(), ilu);
        QCOMPARE(m_w->znajdzKlienta(ANNA)->konto(), KONTO);

        // Zmieniła nazwisko i numer na stronie – dalej ta sama osoba, z nowymi danymi
        QVERIFY(m_w->klientZKonta(konto("Anna", "Nowak-Zając", "511 222 333"), &id));
        QCOMPARE(id, ANNA);
        QCOMPARE(m_w->znajdzKlienta(ANNA)->pelneNazwisko(), QString("Anna Nowak-Zając"));

        // To samo nazwisko, ale inny telefon albo inne konto = inna osoba
        QVERIFY(m_w->klientZKonta(konto("Piotr", "Kowalski", "999 888 777", "inne-konto"), &id));
        QCOMPARE(m_w->klienci().size(), ilu + 1);
        // Rezerwacja przez telefon nie ma konta: znana osoba bez zmian w danych, nieznana dopisana
        QVERIFY(m_w->klientZKonta(Klient(QString(), "", "Kowalski", "999888777"), &id));
        QCOMPARE(m_w->znajdzKlienta(id)->pelneNazwisko(), QString("Piotr Kowalski"));
        QCOMPARE(m_w->znajdzKlienta(id)->konto(), QString("inne-konto"));
        QVERIFY(m_w->klientZKonta(Klient(QString(), "Jan", "Bezkonta", "600700801"), &id));
        QCOMPARE(m_w->klienci().size(), ilu + 2);

        // Średnik rozdziela pola w pliku – złe dane z serwera nie mogą go uszkodzić
        QVERIFY(!m_w->klientZKonta(konto("Ewa", " ; ", "600700800", "trzecie-konto"), &id));
        QVERIFY(m_w->klientZKonta(konto("Ewa", "Lis;Zając", "600700800", "trzecie-konto"), &id));
        QCOMPARE(m_w->znajdzKlienta(id)->nazwisko(), QString("Lis Zając"));

        // Konto zostaje w pliku, a starszy plik bez tej kolumny też się wczytuje
        Wypozyczalnia ponownie(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QVERIFY(ponownie.wczytaj());
        QCOMPARE(ponownie.znajdzKlienta(ANNA)->konto(), KONTO);
        QCOMPARE(ponownie.znajdzKlienta("K000002")->konto(), QString());
    }

    // ------------------------------------------------------------------ wydanie rezerwacji

    void wydanie()
    {
        const Rezerwacja r = rezerwacja(wiersz(1, 0, 2, "narty 170, kask M"));
        QCOMPARE(r.id(), QString("R-100001"));
        QCOMPARE(r.opisSprzetu(), QString("Narty 170 cm, Kask M"));
        QCOMPARE(r.brakujace({m_w->znajdzSprzet(KASK_M)}), QList<Rezerwacja::Pozycja>({{"narty", "170"}}));
        m_w->ustawRezerwacje({r});

        QString klient;
        QVERIFY(m_w->klientZKonta(r.klient(), &klient));
        QVERIFY(m_w->wypozycz(klient, {NARTY_170, KASK_M}, r.liczbaDni(), nullptr, nullptr, r.taryfa(), &r));
        QCOMPARE(ostatnie()["rezerwacja"].toString(), r.id());
        QCOMPARE(ostatnie()["konto"].toString(), KONTO);
        QCOMPARE(ostatnie()["klient_telefon"].toString(), QString("700 800 900"));
        QVERIFY(m_w->rezerwacje().isEmpty());

        // Zwrot jest już zwykły, a wypożyczenie klienta bez konta nie wysyła nowych kolumn
        QVERIFY(m_w->zwroc(NARTY_170, false));
        QVERIFY(!ostatnie().contains("rezerwacja"));
        QVERIFY(m_w->wypozycz("K000002", {NARTY_160}, 1));
        QVERIFY(!ostatnie().contains("rezerwacja") && !ostatnie().contains("konto"));
    }

    void cenaZRezerwacji()
    {
        // Według cennika: narty 60 zł i kask 15 zł za dzień, kaucja 400 zł
        const QStringList komplet{NARTY_170, KASK_M};
        QCOMPARE(m_w->wycen(komplet, 2).cena, 150.0);

        // Cennik podrożał po rezerwacji – obowiązuje jej cena i kaucja
        const Rezerwacja tania = rezerwacja(wiersz(1, 0, 2, "narty 170, kask M", 99.99, 350.0));
        const Wypozyczalnia::Wycena w = m_w->wycen(komplet, 2, "dzienna", &tania);
        QCOMPARE(w.cena, 99.99);
        QCOMPARE(w.kaucja, 350.0);
        QCOMPARE(w.razem, 449.99);
        QCOMPARE(w.ceny.value(NARTY_170) + w.ceny.value(KASK_M), 99.99);
        QVERIFY(w.ceny.value(NARTY_170) > w.ceny.value(KASK_M));

        // Inna liczba dni, inny sprzęt albo taryfa na godziny – zwykły cennik
        QCOMPARE(m_w->wycen(komplet, 3, "dzienna", &tania).cena, 225.0);
        QCOMPARE(m_w->wycen({NARTY_160, KASK_M}, 2, "dzienna", &tania).cena, 150.0);
        QCOMPARE(m_w->wycen({NARTY_170}, 2, "dzienna", &tania).cena, 120.0);
        QCOMPARE(m_w->wycen(komplet, 2, "godzinowa", &tania).cena, 38.0);

        // Cennik staniał – klient płaci mniej, niż było w rezerwacji
        const Rezerwacja droga = rezerwacja(wiersz(1, 0, 2, "narty 170, kask M", 500.0, 900.0));
        QCOMPARE(m_w->wycen(komplet, 2, "dzienna", &droga).razem, 550.0);

        // Ceny z rezerwacji trafiają do wypożyczenia
        QVERIFY(m_w->wypozycz(ANNA, komplet, 2, nullptr, nullptr, "dzienna", &tania));
        QCOMPARE(m_w->wypozyczenia().back().sumaCen(), 99.99);
        QCOMPARE(m_w->wypozyczenia().back().kaucja(), 350.0);
    }

    // ------------------------------------------------------------------ czy starczy sprzętu

    void odlozonySprzet()
    {
        const QDate dzis = m_zegar->dzis();
        m_w->ustawRezerwacje({rezerwacja(wiersz(1, 3, 2, "narty 170"))});
        QVERIFY(m_w->zagrozoneRezerwacje().isEmpty());

        // Jedyne takie narty wracają za późno albo na czas; inny rozmiar nie przeszkadza
        QCOMPARE(m_w->zagrozoneRezerwacje({NARTY_170}, dzis.addDays(3)), QStringList{"R-100001"});
        QVERIFY(m_w->zagrozoneRezerwacje({NARTY_170}, dzis.addDays(2)).isEmpty());
        QVERIFY(m_w->zagrozoneRezerwacje({NARTY_160, KASK_M}, dzis.addDays(9)).isEmpty());
        QVERIFY(m_w->zagrozoneRezerwacje({NARTY_170}, dzis.addDays(3), "R-100001").isEmpty());   // to ją wydajemy

        // Wypożyczone do dnia przed odbiorem starczą, ale spóźnionych już nie liczymy
        QVERIFY(m_w->wypozycz(ANNA, {NARTY_170}, 2));
        QVERIFY(m_w->zagrozoneRezerwacje().isEmpty());
        m_zegar->przesun(3);
        QCOMPARE(m_w->zagrozoneRezerwacje(), QStringList{"R-100001"});
        QVERIFY(m_w->zwroc(NARTY_170, true));   // uszkodzone też nie
        QCOMPARE(m_w->zagrozoneRezerwacje(), QStringList{"R-100001"});
        QVERIFY(m_w->zmienStan(NARTY_170, StanSprzetu::Dostepny));
        QVERIFY(m_w->zagrozoneRezerwacje().isEmpty());

        // Dwie rezerwacje na jedną sztukę: pierwszeństwo ma starsza
        m_w->ustawRezerwacje({rezerwacja(wiersz(2, 0, 2, "kask M")), rezerwacja(wiersz(1, 1, 1, "kask M"))});
        QCOMPARE(m_w->zagrozoneRezerwacje(), QStringList{"R-100002"});
    }

    // ------------------------------------------------------------------ zapytania do serwera

    void serwer()
    {
        QTcpServer udawany;
        QVERIFY(udawany.listen(QHostAddress::LocalHost));
        QByteArray kod = "200";
        QJsonArray odpowiedz;
        QString zapytanie;
        QByteArray tresc;
        connect(&udawany, &QTcpServer::newConnection, &udawany, [&] {
            QTcpSocket* gniazdo = udawany.nextPendingConnection();
            connect(gniazdo, &QTcpSocket::readyRead, gniazdo, [&, gniazdo] {
                const QByteArray dane = gniazdo->readAll();
                zapytanie = QUrl::fromPercentEncoding(dane.left(dane.indexOf(" HTTP/")));
                tresc = dane.mid(dane.indexOf("\r\n\r\n") + 4);
                const QByteArray wynik = QJsonDocument(odpowiedz).toJson(QJsonDocument::Compact);
                gniazdo->write("HTTP/1.1 " + kod + " x\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                               + QByteArray::number(wynik.size()) + "\r\n\r\n" + wynik);
                gniazdo->disconnectFromHost();
            });
        });
        SiecOddzialow siec(QString("http://127.0.0.1:%1").arg(udawany.serverPort()), "sb_secret_test", *m_w, *m_kolejka);

        // Rezerwacje: czekające od dziś, z danymi klienta; wiersz bez sensu jest pomijany
        QList<Rezerwacja> rezerwacje;
        QString blad = "-";
        const auto pobierz = [&] {
            blad = "-";
            siec.pobierzRezerwacje(this, [&](const QList<Rezerwacja>& r, const QString& b) { rezerwacje = r; blad = b; });
        };
        odpowiedz = {wiersz(1, 0, 2, "narty 170"), QJsonObject{{"id", "R-2"}}};
        pobierz();
        QTRY_COMPARE(blad, QString());
        QCOMPARE(rezerwacje.size(), 1);
        QCOMPARE(rezerwacje[0].klient().pelneNazwisko(), QString("Ewa Zając"));
        QVERIFY(zapytanie.startsWith("GET /rest/v1/rezerwacje?"));
        QVERIFY(zapytanie.contains("&oddzial=eq.ZAKOPANE&status=eq.nowa&data_od=gte." + m_zegar->dzis().toString(Qt::ISODate)));

        // Zrozumiały komunikat, gdy klucz jest publiczny albo baza sprzed wersji 1.6.0
        kod = "401";
        pobierz();
        QTRY_VERIFY(blad.contains("sb_secret_"));
        kod = "404";
        pobierz();
        QTRY_VERIFY(blad.contains("aktualizacja-1.6.0.sql"));
        kod = "200";

        // Anulowanie kilku naraz: tylko czekających; brak numeru w odpowiedzi = klient był szybszy
        QStringList anulowane;
        const auto anuluj = [&] {
            blad = "-";
            siec.anulujRezerwacje({"R-100001", "R-100002"}, this, [&](const QStringList& ktore, const QString& b) {
                anulowane = ktore;
                blad = b;
            });
        };
        odpowiedz = {QJsonObject{{"id", "R-100001"}}};
        anuluj();
        QTRY_COMPARE(blad, QString());
        QCOMPARE(anulowane, QStringList{"R-100001"});
        QCOMPARE(QUrl::fromPercentEncoding(zapytanie.toUtf8()),
                 QString("PATCH /rest/v1/rezerwacje?select=id&status=eq.nowa&id=in.(\"R-100001\",\"R-100002\")"));
        QCOMPARE(tresc, QByteArray("{\"status\":\"anulowana\"}"));
        odpowiedz = {};
        anuluj();
        QTRY_COMPARE(blad, QString());
        QVERIFY(anulowane.isEmpty());

        // Konta po nazwisku
        odpowiedz = {QJsonObject{{"id", KONTO}, {"imie", "Ewa"}, {"nazwisko", "Zając"}, {"telefon", "700800900"}}};
        std::vector<Klient> konta;
        siec.szukajKont(" Zaj ", this, [&](const std::vector<Klient>& k, const QString&) { konta = k; });
        QTRY_COMPARE(konta.size(), std::size_t(1));
        QCOMPARE(konta[0].konto(), KONTO);
        QVERIFY(zapytanie.contains("potwierdzone=is.true&nazwisko=ilike.Zaj*&"));
    }
};

QTEST_GUILESS_MAIN(TestRezerwacje)
#include "test_rezerwacje.moc"
