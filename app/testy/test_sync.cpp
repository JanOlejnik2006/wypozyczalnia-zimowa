// Testy kolejki synchronizacji: zapis i odczyt pliku, operacje dopisywane przez Wypozyczalnia
// (wypożyczenie, zwrot, przedłużenie, nowy sprzęt, zmiana stanu) i zapytania do serwera.
// Bez internetu – sprawdza, co zostałoby wysłane, a połączenie z udawanym serwerem.

#include <QtTest>

#include <QJsonArray>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/serwer_supabase.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "model/rodzaje_sprzetu.h"

namespace {

const QString NARTY = "6CB3DC42";
const QString BUTY = "A214986A";
const QString KASK_W_SERWISIE = "3239C16A";
const QString ANNA = "K000001";

}  // namespace

class TestSync : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_repozytorium;
    std::unique_ptr<Zegar> m_zegar;
    std::unique_ptr<KolejkaSync> m_kolejka;
    std::unique_ptr<Wypozyczalnia> m_w;

    QString plikKolejki() const { return m_folder->filePath("kolejka_sync.txt"); }

    const KolejkaSync::Operacja& ostatnia() const { return m_kolejka->operacje().back(); }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        QVERIFY(m_folder->isValid());
        m_repozytorium = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), DANE_TESTOWE);
        QVERIFY(m_repozytorium->przygotuj());
        m_zegar = std::make_unique<Zegar>();
        m_kolejka = std::make_unique<KolejkaSync>(plikKolejki(), "zakopane");
        QVERIFY(m_kolejka->wczytaj());
        m_w = std::make_unique<Wypozyczalnia>(*m_repozytorium, *m_zegar, "ZAKOPANE");
        QVERIFY(m_w->wczytaj());
        m_w->ustawKolejke(m_kolejka.get());
    }

    void pustaNaStart()
    {
        QVERIFY(m_kolejka->pusta());
        QVERIFY(!QFile::exists(plikKolejki()));
    }

    void wypozyczenieDopisujeOperacje()
    {
        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 3, &id));
        QCOMPARE(m_kolejka->rozmiar(), 1);

        const KolejkaSync::Operacja& op = ostatnia();
        QCOMPARE(op.typ, QString("wypozyczenie"));
        QVERIFY(op.id.startsWith("ZAKOPANE-OP-"));
        QCOMPARE(op.czas.date(), m_zegar->dzis());

        const QJsonArray sprzet = op.dane["sprzet"].toArray();
        QCOMPARE(sprzet.size(), 2);
        QCOMPARE(sprzet.at(0)["uid"].toString(), NARTY);
        QCOMPARE(sprzet.at(0)["stan"].toString(), QString("wypozyczony"));
        QCOMPARE(sprzet.at(0)["cechy"]["dlugosc"].toInt(), 170);   // liczba, nie tekst

        const QJsonObject w = op.dane["wypozyczenie"].toObject();
        QCOMPARE(w["id"].toString(), id);
        QCOMPARE(w["klient_nazwisko"].toString(), QString("Nowak"));
        QCOMPARE(w["status"].toString(), QString("otwarte"));
        QCOMPARE(w["kaucja"].toDouble(), 450.0);
        QCOMPARE(op.dane["pozycje"].toArray().size(), 2);
        QVERIFY(op.dane["pozycje"].toArray().at(0)["data_zwrotu"].isNull());
    }

    // Wymiana idzie jako zwrot starej sztuki i nowa pozycja – serwer nie potrzebuje niczego nowego
    void wymianaSprzetu()
    {
        const QString WIEKSZE = "22EED56A";
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 3));
        QVERIFY(m_w->wymien(BUTY, WIEKSZE, false));
        QCOMPARE(m_kolejka->rozmiar(), 2);
        QCOMPARE(ostatnia().typ, QString("zwrot"));
        QCOMPARE(ostatnia().dane["sprzet"].toArray().size(), 2);

        // Najpierw zwolnione buty, potem nowe: serwer nie pozwala wypożyczyć sztuki dwa razy naraz
        QList<QJsonArray> pozycje;
        for (const auto& zapytanie : SerwerSupabase::zapytania(ostatnia(), m_kolejka->oddzial())) {
            if (zapytanie.tabela == "pozycje_wypozyczenia") pozycje << zapytanie.wiersze;
        }
        QCOMPARE(pozycje.size(), 2);
        QCOMPARE(pozycje[0].size(), 1);
        QCOMPARE(pozycje[0].at(0)["uid"].toString(), BUTY);
        QVERIFY(pozycje[0].at(0)["data_zwrotu"].isString());
        QCOMPARE(pozycje[1].size(), 2);
        QVERIFY(!pozycje[1].at(1).toObject().contains("data_zwrotu"));
    }

    void pracownikWLogu()
    {
        m_w->ustawPracownika("anna");
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        QCOMPARE(ostatnia().dane["pracownik"].toString(), QString("anna"));
        QVERIFY(!ostatnia().dane["wypozyczenie"].toObject().contains("pracownik"));   // nie ma takiej kolumny
    }

    void zwrotIZamkniecie()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 3));
        QVERIFY(m_w->zwroc(NARTY, false));
        QCOMPARE(ostatnia().typ, QString("zwrot"));
        QCOMPARE(ostatnia().uid, NARTY);
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["stan"].toString(), QString("dostepny"));
        QCOMPARE(ostatnia().dane["wypozyczenie"]["status"].toString(), QString("otwarte"));

        QVERIFY(m_w->zwroc(BUTY, true));
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["stan"].toString(), QString("uszkodzony"));
        QCOMPARE(ostatnia().dane["wypozyczenie"]["status"].toString(), QString("zamkniete"));
        const QJsonArray pozycje = ostatnia().dane["pozycje"].toArray();
        for (const QJsonValue& p : pozycje) {
            QCOMPARE(p["data_zwrotu"].toString(), m_zegar->dzis().toString(Qt::ISODate));
            QCOMPARE(p["oddzial_zwrotu"].toString(), QString("ZAKOPANE"));
        }
        QCOMPARE(m_kolejka->rozmiar(), 3);
    }

    void przedluzenie()
    {
        QString id;
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 2, &id));
        QVERIFY(m_w->przedluz(id, 1));
        QCOMPARE(ostatnia().typ, QString("przedluzenie"));
        QVERIFY(ostatnia().uid.isEmpty());
        QCOMPARE(ostatnia().dane["wypozyczenie"]["data_do"].toString(),
                 m_zegar->dzis().addDays(3).toString(Qt::ISODate));
        QCOMPARE(ostatnia().dane["pozycje"].toArray().at(0)["cena"].toDouble(), 180.0);
    }

    // Serwer wymaga data_do późniejszej niż data_od – na godziny idą pełne chwile ze strefą czasową
    void wypozyczenieNaGodziny()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 2, nullptr, nullptr, "godzinowa"));
        const QJsonObject w = ostatnia().dane["wypozyczenie"].toObject();
        const QDateTime od = QDateTime::fromString(w["data_od"].toString(), Qt::ISODate);
        const QDateTime doChwili = QDateTime::fromString(w["data_do"].toString(), Qt::ISODate);
        QCOMPARE(od.secsTo(doChwili), qint64(2 * 3600));
        QVERIFY(QRegularExpression("[+-]\\d\\d:\\d\\d$|Z$").match(w["data_od"].toString()).hasMatch());
        QVERIFY(!w.contains("taryfa"));                          // takiej kolumny na serwerze nie ma
        QCOMPARE(ostatnia().dane["taryfa"].toString(), QString("godzinowa"));
    }

    void sprzet()
    {
        auto kask = std::make_unique<Kask>("AABBCCDD", "Kask S");
        QVERIFY(kask->ustawCechy("rozmiar=S"));
        QVERIFY(m_w->dodajSprzet(std::move(kask)));
        QCOMPARE(ostatnia().typ, QString("nowy_sprzet"));
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["cechy"]["rozmiar"].toString(), QString("S"));
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["oddzial_macierzysty"].toString(), QString("ZAKOPANE"));

        QVERIFY(m_w->zmienStan(KASK_W_SERWISIE, StanSprzetu::Dostepny));
        QCOMPARE(ostatnia().typ, QString("zmiana_stanu"));
        QCOMPARE(ostatnia().uid, KASK_W_SERWISIE);
    }

    void nieudanaZmianaNieTrafiaDoKolejki()
    {
        QVERIFY(!m_w->wypozycz(ANNA, {KASK_W_SERWISIE}, 1));
        QVERIFY(!m_w->zwroc(NARTY, false));
        QVERIFY(m_kolejka->pusta());
    }

    void plikPrzetrwaPonowneUruchomienie()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY}, 1));
        QVERIFY(m_w->zwroc(NARTY, false));
        const QString pierwszaId = m_kolejka->operacje().front().id;
        QVERIFY(pierwszaId != ostatnia().id);

        KolejkaSync ponownie(plikKolejki(), "ZAKOPANE");
        QVERIFY(ponownie.wczytaj());
        QCOMPARE(ponownie.rozmiar(), 2);
        QCOMPARE(ponownie.operacje()[0].id, pierwszaId);
        QCOMPARE(ponownie.operacje()[1].dane, ostatnia().dane);
        QCOMPARE(ponownie.operacje()[1].czas, ostatnia().czas);

        // Wysłana operacja znika z pliku
        QVERIFY(ponownie.usunPierwsza());
        KolejkaSync poWyslaniu(plikKolejki(), "ZAKOPANE");
        QVERIFY(poWyslaniu.wczytaj());
        QCOMPARE(poWyslaniu.rozmiar(), 1);
        QCOMPARE(poWyslaniu.operacje()[0].typ, QString("zwrot"));
    }

    void uszkodzonyPlik()
    {
        QFile plik(plikKolejki());
        QVERIFY(plik.open(QIODevice::WriteOnly));
        plik.write("ZAKOPANE-OP-1;zwrot;6CB3DC42;to nie data;{}\n");
        plik.close();
        KolejkaSync kolejka(plikKolejki(), "ZAKOPANE");
        QString blad;
        QVERIFY(!kolejka.wczytaj(&blad));
        QVERIFY(blad.contains("linia 1"));
    }

    void zapytaniaDoSerwera()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 3));
        const auto z = SerwerSupabase::zapytania(ostatnia(), m_kolejka->oddzial());

        // Kolejność wg kluczy obcych: oddziały, sprzęt, wypożyczenie, pozycje, log operacji
        QCOMPARE(z.size(), size_t(5));
        QCOMPARE(z[0].tabela, QString("oddzialy"));
        QVERIFY(!z[0].nadpisz);
        QCOMPARE(z[0].wiersze.size(), 1);
        QCOMPARE(z[0].wiersze.at(0)["id"].toString(), QString("ZAKOPANE"));
        QCOMPARE(z[1].tabela, QString("sprzet"));
        QCOMPARE(z[2].tabela, QString("wypozyczenia"));
        QCOMPARE(z[3].tabela, QString("pozycje_wypozyczenia"));
        QCOMPARE(z[3].wiersze.size(), 2);
        QCOMPARE(z[4].tabela, QString("operacje"));
        QVERIFY(!z[4].nadpisz);   // powtórzona operacja nie robi duplikatu
        QCOMPARE(z[4].wiersze.at(0)["id_operacji"].toString(), ostatnia().id);
        QVERIFY(z[4].wiersze.at(0)["uid"].isNull());   // dwie sztuki – bez jednego UID
        QVERIFY(QRegularExpression("[+-]\\d\\d:\\d\\d$|Z$").match(z[4].wiersze[0]["czas"].toString()).hasMatch());

        QVERIFY(m_w->przedluz(m_w->wypozyczenia().back().id(), 1));
        const auto przedluzenie = SerwerSupabase::zapytania(ostatnia(), m_kolejka->oddzial());
        QCOMPARE(przedluzenie.size(), size_t(5));   // też ze sprzętem – serwer może go jeszcze nie znać
        QCOMPARE(przedluzenie[1].wiersze.size(), 2);
    }

    // Supabase nie wpuszcza z kluczem tajnym programu, który przedstawia się jak przeglądarka
    void podpisProgramu()
    {
        QTcpServer udawany;
        QVERIFY(udawany.listen(QHostAddress::LocalHost));
        QByteArray zapytanie;
        connect(&udawany, &QTcpServer::newConnection, &udawany, [&] {
            QTcpSocket* gniazdo = udawany.nextPendingConnection();
            connect(gniazdo, &QTcpSocket::readyRead, gniazdo, [&zapytanie, gniazdo] {
                zapytanie += gniazdo->readAll().toLower();
                gniazdo->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 2\r\nConnection: close\r\n\r\n[]");
                gniazdo->disconnectFromHost();
            });
        });
        SerwerSupabase serwer(QString("http://127.0.0.1:%1").arg(udawany.serverPort()), "klucz", *m_kolejka);
        serwer.uruchom();
        QTRY_COMPARE(serwer.stan(), SerwerSupabase::Stan::Online);
        QVERIFY(zapytanie.contains("user-agent: wypozyczalnia\r\n"));
    }

    void poprawionySprzetINowaNaklejka()
    {
        std::unique_ptr<Sprzet> poprawiony = Sprzet::utworz("narty", NARTY, "Narty allmountain 175");
        QVERIFY(poprawiony->ustawCechy("dlugosc=175,din=9"));
        QVERIFY(m_w->zmienSprzet(NARTY, std::move(poprawiony)));
        QCOMPARE(m_kolejka->rozmiar(), 1);
        QCOMPARE(ostatnia().typ, QString("zmiana_stanu"));   // typy operacji z listy dozwolonej przez serwer
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["cechy"]["dlugosc"].toInt(), 175);

        std::unique_ptr<Sprzet> nowa = Sprzet::utworz("narty", "AABBCCDD", "Narty allmountain 175");
        QVERIFY(nowa->ustawCechy("dlugosc=175,din=9"));
        QVERIFY(m_w->zmienSprzet(NARTY, std::move(nowa)));
        QCOMPARE(m_kolejka->rozmiar(), 3);
        const KolejkaSync::Operacja& dodana = m_kolejka->operacje()[1];
        QCOMPARE(dodana.typ, QString("nowy_sprzet"));
        QCOMPARE(dodana.dane["sprzet"].toArray().at(0)["uid"].toString(), QString("AABBCCDD"));
        QCOMPARE(dodana.dane["sprzet"].toArray().at(0)["stan"].toString(), QString("dostepny"));
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["uid"].toString(), NARTY);   // stary numer nie jest już dostępny
        QCOMPARE(ostatnia().dane["sprzet"].toArray().at(0)["stan"].toString(), QString("zgubiony"));
    }

    // Poprawiony telefon trafia na serwer przy niezwróconym sprzęcie – tam widzą go inne oddziały
    void poprawioneDaneKlienta()
    {
        QVERIFY(m_w->zmienKlienta(ANNA, "Anna", "Nowak", "600 111 222"));
        QCOMPARE(m_kolejka->rozmiar(), 0);   // nic nie wypożyczyła
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 1));
        QVERIFY(m_w->zwroc(BUTY, false));
        QVERIFY(m_w->zmienKlienta(ANNA, "Anna", "Nowak", "600 999 888"));
        QCOMPARE(m_kolejka->rozmiar(), 3);
        QCOMPARE(ostatnia().typ, QString("zmiana_stanu"));
        QCOMPARE(ostatnia().dane["wypozyczenie"]["klient_telefon"].toString(), QString("600 999 888"));
        // Poza danymi klienta nic się nie zmienia: ani stan sprzętu, ani przyjęty wcześniej zwrot
        for (const SerwerSupabase::Zapytanie& z : SerwerSupabase::zapytania(ostatnia(), "ZAKOPANE")) {
            if (z.tabela == "sprzet") QVERIFY(!z.nadpisz);
            if (z.tabela != "pozycje_wypozyczenia" || !z.nadpisz) continue;
            QCOMPARE(z.wiersze.size(), 1);
            QCOMPARE(z.wiersze.at(0)["uid"].toString(), NARTY);
            QVERIFY(!z.wiersze.at(0).toObject().contains("data_zwrotu"));
        }
    }

    // Oddana różnica za naprawę trafia na serwer jako poprawiona kara tej jednej sztuki
    void oddanaRoznica()
    {
        QVERIFY(m_w->wypozycz(ANNA, {NARTY, BUTY}, 1));
        QVERIFY(m_w->zwroc(NARTY, true));
        QVERIFY(m_w->zwroc(BUTY, false));
        const int przedtem = m_kolejka->rozmiar();
        QVERIFY(m_w->oddajRoznice(NARTY, 100.0));
        QCOMPARE(m_kolejka->rozmiar(), przedtem + 1);
        QCOMPARE(ostatnia().typ, QString("zwrot"));
        const QJsonArray pozycje = ostatnia().dane["pozycje"].toArray();
        QCOMPARE(pozycje.size(), 1);
        QCOMPARE(pozycje.at(0)["uid"].toString(), NARTY);
        QCOMPARE(pozycje.at(0)["kara"].toDouble(), 300.0);
        QCOMPARE(ostatnia().dane["wypozyczenie"]["status"].toString(), QString("zamkniete"));
    }
};

QTEST_GUILESS_MAIN(TestSync)
#include "test_sync.moc"
