// Testy współpracy oddziałów: zwrot sprzętu wypożyczonego gdzie indziej, dopłata, zamówienia,
// zmiany z serwera i zabezpieczenie przed cofnięciem zwrotu przez starszą operację z kolejki.
// Bez internetu – „serwer” to wiersze JSON takie, jakie odsyła Supabase, a długie listy oddaje udawany serwer HTTP.

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "dane/kolejka_sync.h"
#include "konfiguracja.h"
#include "dane/repozytorium_plikowe.h"
#include "dane/serwer_supabase.h"
#include "dane/siec_oddzialow.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const QString NARTY = "6CB3DC42";
const QString BUTY = "A214986A";
const QString ANNA = "K000001";

// Udawany PostgREST: tabela „sprzet” z pamięci, pozostałe puste. Jak Supabase oddaje najwyżej 1000 wierszy naraz.
class UdawanySerwer : public QTcpServer {
public:
    QJsonArray sprzet;
    QStringList sciezki;   // o co pytano

    UdawanySerwer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* gniazdo = nextPendingConnection();
            connect(gniazdo, &QTcpSocket::readyRead, gniazdo, [this, gniazdo] {
                const QUrl adres(QString::fromLatin1(gniazdo->readAll().split(' ').value(1)));
                sciezki << adres.path().section('/', -1) + "?" + adres.query();
                QJsonArray wiersze;
                if (adres.path().endsWith("/sprzet")) {
                    const QUrlQuery pytanie(adres);
                    const int od = pytanie.queryItemValue("offset").toInt();
                    const int ile = pytanie.hasQueryItem("limit") ? pytanie.queryItemValue("limit").toInt() : 1000;
                    for (int i = od; i < sprzet.size() && i < od + std::min(ile, 1000); ++i) wiersze.append(sprzet[i]);
                }
                const QByteArray tresc = QJsonDocument(wiersze).toJson(QJsonDocument::Compact);
                gniazdo->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                               + QByteArray::number(tresc.size()) + "\r\n\r\n" + tresc);
                gniazdo->disconnectFromHost();
            });
        });
    }
};

}  // namespace

class TestOddzialy : public QObject {
    Q_OBJECT

private:
    // Jedno stanowisko: własny folder danych, kolejka i oddział
    struct Stanowisko {
        QTemporaryDir folder;
        std::unique_ptr<RepozytoriumPlikowe> repozytorium;
        std::unique_ptr<KolejkaSync> kolejka;
        std::unique_ptr<Wypozyczalnia> w;

        const KolejkaSync::Operacja& ostatnia() const { return kolejka->operacje().back(); }
        void wyczyscKolejke() { while (!kolejka->pusta()) kolejka->usunPierwsza(); }
    };

    Zegar m_zegar;
    std::unique_ptr<Stanowisko> m_zakopane;
    std::unique_ptr<Stanowisko> m_szczyrk;

    std::unique_ptr<Stanowisko> stanowisko(const QString& oddzial)
    {
        auto s = std::make_unique<Stanowisko>();
        s->repozytorium = std::make_unique<RepozytoriumPlikowe>(s->folder.path(), DANE_TESTOWE);
        QFile oplaty(s->folder.filePath("oplaty.txt"));
        if (oplaty.open(QIODevice::WriteOnly)) oplaty.write("zwrot_w_innym_oddziale;30.00\nzamowienie_z_innego_oddzialu;50.00\n");
        oplaty.close();
        s->kolejka = std::make_unique<KolejkaSync>(s->folder.filePath("kolejka_sync.txt"), oddzial);
        s->w = std::make_unique<Wypozyczalnia>(*s->repozytorium, m_zegar, oddzial);
        QString blad;
        if (!s->repozytorium->przygotuj(&blad, oddzial) || !s->w->wczytaj(&blad)) qWarning() << blad;
        s->w->ustawKolejke(s->kolejka.get());
        return s;
    }

    // Wypożyczenie z ostatniej operacji w takiej postaci, w jakiej odesłałby je serwer
    static QJsonObject zSerwera(const KolejkaSync::Operacja& op)
    {
        QJsonObject wiersz = op.dane["wypozyczenie"].toObject();
        for (const char* pole : {"data_od", "data_do"}) {
            const QString data = wiersz[pole].toString();
            if (!data.contains('T')) wiersz[pole] = data + "T00:00:00+00:00";
        }
        wiersz["zmieniono"] = "2026-12-05T04:43:17.100154+00:00";
        QJsonArray pozycje;
        for (const QJsonValue& p : op.dane["pozycje"].toArray()) {
            QJsonObject pozycja = p.toObject();
            for (const QJsonValue& s : op.dane["sprzet"].toArray()) {
                if (s["uid"] == pozycja["uid"]) pozycja["sprzet"] = s;
            }
            pozycje.append(pozycja);
        }
        wiersz["pozycje_wypozyczenia"] = pozycje;
        return wiersz;
    }

private slots:
    void init()
    {
        m_zakopane = stanowisko("ZAKOPANE");
        m_szczyrk = stanowisko("SZCZYRK");
    }

    void cleanup() { m_zegar.resetuj(); }

    // Przykładowy sprzęt jest z Zakopanego – inny oddział zaczyna bez niego (przyjdzie z serwera)
    void innyOddzialBezPrzykladowegoSprzetu()
    {
        QCOMPARE(m_zakopane->w->sprzet().size(), std::size_t(11));
        QVERIFY(m_szczyrk->w->sprzet().empty());
        QVERIFY(!m_szczyrk->w->cennik().pusty());
    }

    void zwrotWInnymOddziale()
    {
        QString id;
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY, BUTY}, 2, &id));
        QString blad;
        auto obce = ObceWypozyczenie::zJson(zSerwera(m_zakopane->ostatnia()), &blad);
        QVERIFY2(obce, qPrintable(blad));
        QCOMPARE(obce->wypozyczenie().id(), id);
        QCOMPARE(obce->wypozyczenie().liczbaDni(), 2);
        QVERIFY(obce->klient().contains("Anna Nowak"));

        // Dwa dni po terminie: kara jak u siebie i dopłata za sztukę
        m_zegar.przesun(4);
        const Wypozyczalnia::WynikZwrotu koszt = m_szczyrk->w->kosztZwrotuObcego(*obce, NARTY, false);
        QCOMPARE(koszt.karaSpoznienie, 160.0);
        QCOMPARE(koszt.doplataOddzial, 30.0);
        QCOMPARE(koszt.kara, 190.0);

        Wypozyczalnia::WynikZwrotu wynik;
        QVERIFY2(m_szczyrk->w->zwrocObce(*obce, NARTY, false, &wynik, &blad), qPrintable(blad));
        QVERIFY(!wynik.wszystkoZwrocone);
        QVERIFY(!m_szczyrk->w->zwrocObce(*obce, NARTY, false, nullptr, &blad));   // drugi raz się nie da
        QCOMPARE(m_szczyrk->w->kosztZwrotuObcego(*obce, BUTY, true, 40.0).kara, 80.0 + 40.0 + 30.0);   // tańsza naprawa
        QVERIFY(m_szczyrk->w->zwrocObce(*obce, BUTY, true, &wynik));
        QVERIFY(wynik.wszystkoZwrocone);
        QCOMPARE(wynik.kara, 80.0 + 150.0 + 30.0);
        QCOMPARE(wynik.rozliczenie, 450.0 - 190.0 - 260.0);

        // Sprzęt został w Szczyrku, nadal należy do Zakopanego i da się go wypożyczyć na miejscu
        const Sprzet* narty = m_szczyrk->w->znajdzSprzet(NARTY);
        QVERIFY(narty);
        QCOMPARE(narty->lokalizacja(), QString("SZCZYRK"));
        QCOMPARE(narty->oddzial(), QString("ZAKOPANE"));
        QVERIFY(m_szczyrk->w->sprzetDoWypozyczenia(NARTY));
        QCOMPARE(m_szczyrk->w->znajdzSprzet(BUTY)->stan(), StanSprzetu::Uszkodzony);

        // Na serwer idzie wypożyczenie Zakopanego ze zwrotem w Szczyrku
        const KolejkaSync::Operacja& op = m_szczyrk->ostatnia();
        QCOMPARE(op.typ, QString("zwrot"));
        QCOMPARE(op.dane["wypozyczenie"]["id"].toString(), id);
        QCOMPARE(op.dane["wypozyczenie"]["status"].toString(), QString("zamkniete"));
        QVERIFY(!op.dane["wypozyczenie"].toObject().contains("pozycje_wypozyczenia"));   // nie ma takiej kolumny
        QCOMPARE(op.dane["pozycje"].toArray().size(), 1);
        QCOMPARE(op.dane["pozycje"].toArray().at(0)["oddzial_zwrotu"].toString(), QString("SZCZYRK"));
    }

    void bezDoplatyWeWlasnymOddziale()
    {
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 2));
        auto obce = ObceWypozyczenie::zJson(zSerwera(m_zakopane->ostatnia()));
        QVERIFY(obce);
        QCOMPARE(m_zakopane->w->kosztZwrotuObcego(*obce, NARTY, false).kara, 0.0);
    }

    void godzinoweZSerwera()
    {
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 3, nullptr, nullptr, "godzinowa"));
        const Wypozyczenie& nasze = m_zakopane->w->wypozyczenia().back();
        auto obce = ObceWypozyczenie::zJson(zSerwera(m_zakopane->ostatnia()));
        QVERIFY(obce);
        if (nasze.poczatek().toUTC().time() != QTime(0, 0)) {
            QCOMPARE(obce->wypozyczenie().godziny(), 3);
            QCOMPARE(obce->wypozyczenie().termin(), nasze.termin());
        }
    }

    void niepelneDaneZSerwera()
    {
        QString blad;
        QVERIFY(!ObceWypozyczenie::zJson({}, &blad));
        QVERIFY(!blad.isEmpty());
    }

    // Oddział macierzysty dowiaduje się o zwrocie z serwera
    void zwrotGdzieIndziejZamykaNasze()
    {
        QString id;
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY, BUTY}, 2, &id));
        auto obce = ObceWypozyczenie::zJson(zSerwera(m_zakopane->ostatnia()));
        m_zakopane->wyczyscKolejke();
        QVERIFY(m_szczyrk->w->zwrocObce(*obce, NARTY, false));
        QJsonArray sprzet = m_szczyrk->ostatnia().dane["sprzet"].toArray();
        QJsonArray zwroty{m_szczyrk->ostatnia().dane["pozycje"].toArray().at(0)};

        QStringList opisy;
        QVERIFY(m_zakopane->w->zastosujZSerwera(sprzet, zwroty, &opisy));
        QCOMPARE(opisy.size(), 2);   // zwrot i nowa lokalizacja
        const Wypozyczenie* nasze = m_zakopane->w->znajdzWypozyczenie(id);
        QVERIFY(nasze->pozycja(NARTY)->zwrocona());
        QCOMPARE(nasze->pozycja(NARTY)->kara(), 30.0);
        QVERIFY(nasze->otwarte());
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->lokalizacja(), QString("SZCZYRK"));
        QVERIFY(!m_zakopane->w->sprzetDoWypozyczenia(NARTY));
        QVERIFY(!m_zakopane->w->zmienStan(NARTY, StanSprzetu::WSerwisie));   // to już sprawa Szczyrku

        // Drugi raz te same dane niczego nie zmieniają
        QVERIFY(m_zakopane->w->zastosujZSerwera(sprzet, zwroty, &(opisy = {})));
        QVERIFY(opisy.isEmpty());

        // Ostatnia sztuka oddana u nas nie nadpisuje wcześniejszego zwrotu w Szczyrku
        QVERIFY(m_zakopane->w->zwroc(BUTY, false));
        QVERIFY(!m_zakopane->w->znajdzWypozyczenie(id)->otwarte());
        const auto z = SerwerSupabase::zapytania(m_zakopane->ostatnia(), "ZAKOPANE");
        for (const SerwerSupabase::Zapytanie& zapytanie : z) {
            for (const QJsonValue& wiersz : zapytanie.wiersze) {
                if (wiersz["uid"].toString() == NARTY) QVERIFY(!zapytanie.nadpisz);
            }
        }
    }

    // Operacja sprzed zwrotu w innym oddziale, wysłana po nim, nie może go cofnąć
    void staraOperacjaNieCofaZwrotu()
    {
        QString id;
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 2, &id));
        QVERIFY(m_zakopane->w->przedluz(id, 1));
        const auto zapytania = SerwerSupabase::zapytania(m_zakopane->ostatnia(), "ZAKOPANE");
        bool pozycje = false;
        for (const SerwerSupabase::Zapytanie& z : zapytania) {
            if (z.tabela == "wypozyczenia") QVERIFY(!z.wiersze.at(0).toObject().contains("status"));
            if (z.tabela == "sprzet") QVERIFY(!z.nadpisz);
            if (z.tabela == "pozycje_wypozyczenia") {
                pozycje = true;
                QVERIFY(!z.wiersze.at(0).toObject().contains("data_zwrotu"));
                QVERIFY(!z.wiersze.at(0).toObject().contains("kara"));
                QCOMPARE(z.wiersze.at(0)["cena"].toDouble(), 180.0);
            }
        }
        QVERIFY(pozycje);
    }

    // Operacja na samym sprzęcie nie wysyła pustego wypożyczenia
    void operacjaBezWypozyczenia()
    {
        QVERIFY(m_zakopane->w->zmienStan(NARTY, StanSprzetu::WSerwisie));
        const auto z = SerwerSupabase::zapytania(m_zakopane->ostatnia(), "ZAKOPANE");
        QCOMPARE(z.size(), std::size_t(3));   // oddziały, sprzęt, log
        QCOMPARE(z[1].tabela, QString("sprzet"));
        QVERIFY(z[1].nadpisz);
    }

    // Sprzęt u nas: nasze pliki są ważniejsze niż serwer; nowy i przesunięty – z serwera
    void sprzetZSerwera()
    {
        QJsonObject nasze = KolejkaSync::wierszSprzetu(*m_zakopane->w->znajdzSprzet(BUTY));
        nasze["stan"] = "w_serwisie";
        QJsonObject nowe = nasze;
        nowe["uid"] = "F0000008";
        nowe["stan"] = "w_transporcie";
        nowe["oddzial_macierzysty"] = "KARPACZ";
        QJsonObject przesuniete = KolejkaSync::wierszSprzetu(*m_zakopane->w->znajdzSprzet(NARTY));
        przesuniete["lokalizacja"] = "SZCZYRK";

        QStringList opisy;
        QVERIFY(m_zakopane->w->zastosujZSerwera({nasze, nowe, przesuniete}, {}, &opisy));
        QCOMPARE(opisy.size(), 2);
        QVERIFY(m_zakopane->w->znajdzSprzet(BUTY)->dostepny());
        QCOMPARE(m_zakopane->w->znajdzSprzet("F0000008")->oddzial(), QString("KARPACZ"));
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->lokalizacja(), QString("SZCZYRK"));

        // Zapisane w plikach
        Wypozyczalnia ponownie(*m_zakopane->repozytorium, m_zegar, "ZAKOPANE");
        QString blad;
        QVERIFY2(ponownie.wczytaj(&blad), qPrintable(blad));
        QCOMPARE(ponownie.znajdzSprzet("F0000008")->stan(), StanSprzetu::WTransporcie);
    }

    // Pełna droga: Szczyrk zamawia, Zakopane wysyła, Szczyrk przyjmuje
    void zamowienie()
    {
        QString blad;
        QVERIFY(!m_zakopane->w->zamow(*m_zakopane->w->znajdzSprzet(NARTY), nullptr, &blad));   // jest na miejscu
        QString id;
        QVERIFY2(m_szczyrk->w->zamow(*m_zakopane->w->znajdzSprzet(NARTY), &id, &blad), qPrintable(blad));
        QVERIFY(id.startsWith("SZCZYRK-Z-"));
        QCOMPARE(m_szczyrk->ostatnia().typ, QString("zamowienie"));
        QJsonObject wiersz = m_szczyrk->ostatnia().dane["zamowienie"].toObject();
        QCOMPARE(wiersz["doplata"].toDouble(), 50.0);
        QCOMPARE(wiersz["z_oddzialu"].toString(), QString("ZAKOPANE"));
        const auto z = SerwerSupabase::zapytania(m_szczyrk->ostatnia(), "SZCZYRK");
        QCOMPARE(z.size(), std::size_t(3));                       // oddziały, zamówienie, log
        QCOMPARE(z[0].wiersze.size(), 2);
        QCOMPARE(z[1].tabela, QString("zamowienia"));

        Zamowienie zamowienie;
        QVERIFY(!Zamowienie::zJson({}, zamowienie));
        QVERIFY(Zamowienie::zJson(wiersz, zamowienie));
        QVERIFY(!m_szczyrk->w->wyslijZamowienie(zamowienie));     // wysyła tylko oddział, w którym sprzęt leży
        QVERIFY(!m_szczyrk->w->przyjmijDostawe(zamowienie));      // jeszcze nie wysłane

        QVERIFY2(m_zakopane->w->wyslijZamowienie(zamowienie, &blad), qPrintable(blad));
        QCOMPARE(m_zakopane->ostatnia().typ, QString("wyslanie"));
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->stan(), StanSprzetu::WTransporcie);
        QVERIFY(!m_zakopane->w->sprzetDoWypozyczenia(NARTY));

        wiersz = m_zakopane->ostatnia().dane["zamowienie"].toObject();
        QCOMPARE(wiersz["status"].toString(), QString("wyslane"));
        wiersz["sprzet"] = m_zakopane->ostatnia().dane["sprzet"].toArray().at(0);
        QVERIFY(Zamowienie::zJson(wiersz, zamowienie));
        QVERIFY(!m_szczyrk->w->anulujZamowienie(zamowienie));     // już jedzie
        QVERIFY2(m_szczyrk->w->przyjmijDostawe(zamowienie, &blad), qPrintable(blad));
        QCOMPARE(m_szczyrk->ostatnia().typ, QString("dostawa"));
        QCOMPARE(m_szczyrk->ostatnia().dane["zamowienie"]["status"].toString(), QString("dostarczone"));
        QVERIFY(m_szczyrk->w->sprzetDoWypozyczenia(NARTY));
        QCOMPARE(m_szczyrk->w->znajdzSprzet(NARTY)->oddzial(), QString("ZAKOPANE"));
    }

    void zamowionySprzetZajety()
    {
        QVERIFY(m_szczyrk->w->zamow(*m_zakopane->w->znajdzSprzet(NARTY)));
        Zamowienie zamowienie;
        QVERIFY(Zamowienie::zJson(m_szczyrk->ostatnia().dane["zamowienie"].toObject(), zamowienie));
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 1));
        QString blad;
        QVERIFY(!m_zakopane->w->wyslijZamowienie(zamowienie, &blad));
        QVERIFY(blad.contains("wypożyczony"));
        QVERIFY(m_zakopane->w->anulujZamowienie(zamowienie));
        QCOMPARE(m_zakopane->ostatnia().dane["zamowienie"]["status"].toString(), QString("anulowane"));
        QCOMPARE(m_zakopane->ostatnia().typ, QString("zamowienie"));   // typ z listy dozwolonej przez serwer
    }

    void numerZSerwera()
    {
        m_zakopane->w->ustawNumerZSerwera(41);
        QString id;
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 1, &id));
        QCOMPARE(id, QString("ZAKOPANE-000042"));
    }

    void bledneOplaty()
    {
        QFile plik(m_zakopane->folder.filePath("oplaty.txt"));
        QVERIFY(plik.open(QIODevice::WriteOnly));
        plik.write("zwrot;30\n");
        plik.close();
        QString blad;
        QVERIFY(!m_zakopane->w->wczytaj(&blad));
        QVERIFY(blad.contains("nieznana opłata"));
    }

    // Nazwę i cechy poprawia oddział, w którym sztuka leży – pozostałe biorą je z serwera
    void poprawkiZInnegoOddzialu()
    {
        QJsonObject narty = KolejkaSync::wierszSprzetu(*m_zakopane->w->znajdzSprzet(NARTY));
        narty["lokalizacja"] = "SZCZYRK";
        QVERIFY(m_zakopane->w->zastosujZSerwera({narty}, {}));
        narty["nazwa"] = "Narty allmountain 175";
        narty["cechy"] = QJsonObject{{"dlugosc", 175}, {"din", 9}};
        QStringList opisy;
        QVERIFY(m_zakopane->w->zastosujZSerwera({narty}, {}, &opisy));
        QCOMPARE(opisy.size(), 1);
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->nazwa(), QString("Narty allmountain 175"));
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->opisCech(), QString("175 cm, DIN 9"));
        QVERIFY(!m_zakopane->w->sprzetDoPoprawy(NARTY));

        // Nieudany zapis cofa wszystko: poprawkę znanej sztuki, nową sztukę i zwrot
        QFile::remove(m_zakopane->folder.filePath("sprzet.txt"));
        QVERIFY(QDir().mkpath(m_zakopane->folder.filePath("sprzet.txt")));   // folder zamiast pliku
        QJsonObject nowe = narty;
        nowe["uid"] = "F0000008";
        nowe["lokalizacja"] = "ZAKOPANE";
        narty["nazwa"] = "Inna nazwa";
        QString blad;
        QVERIFY(!m_zakopane->w->zastosujZSerwera({narty, nowe}, {}, nullptr, &blad));
        QVERIFY(!blad.isEmpty());
        QCOMPARE(m_zakopane->w->znajdzSprzet(NARTY)->nazwa(), QString("Narty allmountain 175"));
        QVERIFY(!m_zakopane->w->znajdzSprzet("F0000008"));
        QCOMPARE(m_zakopane->w->sprzet().size(), std::size_t(11));
    }

    // Zwrot u nas sztuki, którą znamy pod dawną nazwą, nie cofa poprawki na serwerze
    void zwrotZachowujePoprawionaNazwe()
    {
        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 2));
        QJsonObject wypozyczenie = zSerwera(m_zakopane->ostatnia());
        QJsonObject znana = KolejkaSync::wierszSprzetu(*m_zakopane->w->znajdzSprzet(NARTY));
        znana["nazwa"] = "Stara nazwa";
        QVERIFY(m_szczyrk->w->zastosujZSerwera({znana}, {}));
        auto obce = ObceWypozyczenie::zJson(wypozyczenie);
        QVERIFY(m_szczyrk->w->zwrocObce(*obce, NARTY, false));
        QCOMPARE(m_szczyrk->w->sprzet().size(), std::size_t(1));
        QCOMPARE(m_szczyrk->w->znajdzSprzet(NARTY)->nazwa(), QString("Narty allmountain 170"));
        QCOMPARE(m_szczyrk->ostatnia().dane["sprzet"].toArray().at(0)["nazwa"].toString(), QString("Narty allmountain 170"));
    }

    // Wpisany tekst jest zawsze tylko wartością: nie dopisze warunku, nie zmieni tabeli ani nie wyjdzie do SQL
    void wstrzykiwanieDoZapytan()
    {
        UdawanySerwer serwer;
        SiecOddzialow siec(QString("http://127.0.0.1:%1").arg(serwer.serverPort()), "klucz", *m_zakopane->w, *m_zakopane->kolejka);
        const QStringList ataki{"' or '1'='1", "x'; drop table konta;--", "x&uid=neq.x", "x&or=(uid.neq.x)", "x#", "x?select=*",
                                "../konta?select=*", "x),uid.neq.(x", "x%26uid=neq.x", "x\r\nHost: zly"};
        for (const QString& atak : ataki) {
            int odpowiedzi = 0;
            serwer.sciezki.clear();
            siec.znajdzWypozyczenie(atak, this, [&](std::unique_ptr<ObceWypozyczenie>, const QString&) { ++odpowiedzi; });
            siec.szukajKont(atak, this, [&](const std::vector<Klient>&, const QString&) { ++odpowiedzi; });
            siec.anulujRezerwacje({atak}, this, [&](const QStringList&, const QString&) { ++odpowiedzi; });
            QTRY_COMPARE(odpowiedzi, 3);
            QCOMPARE(serwer.sciezki.size(), 3);
            const QStringList pozycje = serwer.sciezki.filter(QRegularExpression("^pozycje_wypozyczenia\\?"));
            const QStringList konta = serwer.sciezki.filter(QRegularExpression("^konta\\?"));
            const QStringList rezerwacje = serwer.sciezki.filter(QRegularExpression("^rezerwacje\\?"));
            QVERIFY2(pozycje.size() == 1 && konta.size() == 1 && rezerwacje.size() == 1, qPrintable(serwer.sciezki.join('\n')));
            QCOMPARE(QUrlQuery(pozycje[0].section('?', 1)).queryItems().size(), 3);
            QCOMPARE(QUrlQuery(konta[0].section('?', 1)).queryItems().size(), 5);
            QCOMPARE(QUrlQuery(rezerwacje[0].section('?', 1)).queryItems().size(), 3);
            QCOMPARE(QUrlQuery(pozycje[0].section('?', 1)).queryItemValue("uid", QUrl::FullyDecoded), "eq." + atak.trimmed().toUpper());
        }

        // Same znaki wzorca nie wypiszą wszystkich kont
        serwer.sciezki.clear();
        for (const char* wzorzec : {"*", "%", "_", " %* ", ""}) {
            siec.szukajKont(wzorzec, this, [](const std::vector<Klient>& konta, const QString&) { QVERIFY(konta.empty()); });
        }
        QTest::qWait(50);
        QVERIFY(serwer.sciezki.isEmpty());

        // Oddział z config.txt stoi wewnątrz or=(…)
        const std::unique_ptr<Stanowisko> dziwny = stanowisko("X,uid.neq.x\")");
        SiecOddzialow dziwna(QString("http://127.0.0.1:%1").arg(serwer.serverPort()), "klucz", *dziwny->w, *dziwny->kolejka);
        bool koniec = false;
        dziwna.pobierzZamowienia(this, [&](const std::vector<Zamowienie>&, const QString&) { koniec = true; });
        QTRY_VERIFY(koniec);
        QCOMPARE(QUrlQuery(serwer.sciezki.last().section('?', 1)).queryItemValue("or", QUrl::FullyDecoded),
                 QString("(z_oddzialu.eq.\"X,UID.NEQ.X\\\")\",do_oddzialu.eq.\"X,UID.NEQ.X\\\")\")"));
    }

    // Klucz i dane klientów tylko szyfrowanym połączeniem
    void serwerTylkoPrzezHttps()
    {
        QTemporaryDir folder;
        const auto szyfrowany = [&folder](const QByteArray& adres) {
            QFile plik(folder.filePath("config.txt"));
            if (plik.open(QIODevice::WriteOnly)) plik.write("serwer_url=" + adres + "\n");
            plik.close();
            Konfiguracja konfiguracja;
            return konfiguracja.wczytaj(plik.fileName()) && konfiguracja.serwerSzyfrowany();
        };
        QVERIFY(szyfrowany("https://projekt.supabase.co"));
        QVERIFY(szyfrowany("http://127.0.0.1:8099"));
        QVERIFY(!szyfrowany("http://projekt.supabase.co"));
        QVERIFY(!szyfrowany("http://127.0.0.1.zly.pl"));
        QVERIFY(!szyfrowany("projekt.supabase.co"));
    }

    // Supabase oddaje najwyżej 1000 wierszy naraz – większa wypożyczalnia nie może gubić reszty
    void dlugieListyZSerwera()
    {
        UdawanySerwer serwer;
        QJsonObject wiersz = KolejkaSync::wierszSprzetu(*m_zakopane->w->znajdzSprzet("D0AC75E7"));
        for (int i = 0; i < 2300; ++i) {
            wiersz["uid"] = QString("F%1").arg(i, 7, 16, QChar('0')).toUpper();
            wiersz["lokalizacja"] = i < 2000 ? "SZCZYRK" : "KARPACZ";   // pełne części: 1000, 1000, 300
            serwer.sprzet.append(wiersz);
        }
        SiecOddzialow siec(QString("http://127.0.0.1:%1").arg(serwer.serverPort()), "klucz", *m_zakopane->w, *m_zakopane->kolejka);

        QSet<QString> dostepne;
        bool koniec = false;
        siec.pobierzDostepne(this, [&](std::vector<std::unique_ptr<Sprzet>> sprzet, const QString& blad) {
            for (const std::unique_ptr<Sprzet>& sztuka : sprzet) dostepne.insert(sztuka->uid());
            koniec = blad.isEmpty();
        });
        QTRY_VERIFY(koniec);
        QCOMPARE(dostepne.size(), 2300);

        // Zmiany: bez otwartych wypożyczeń nie ma o co pytać w zwrotach, a sprzęt przychodzi cały
        serwer.sciezki.clear();
        QSignalSpy zmieniono(&siec, &SiecOddzialow::zmieniono);
        siec.pobierzZmiany();
        QTRY_COMPARE(zmieniono.size(), 1);
        QCOMPARE(m_zakopane->w->sprzet().size(), std::size_t(11 + 2300));
        QVERIFY(serwer.sciezki.filter("pozycje_wypozyczenia").isEmpty());

        QVERIFY(m_zakopane->w->wypozycz(ANNA, {NARTY}, 2));
        m_zakopane->wyczyscKolejke();
        serwer.sciezki.clear();
        siec.pobierzZmiany();
        QTRY_VERIFY(!serwer.sciezki.filter("wypozyczenia?select=id&").isEmpty());
        QVERIFY(serwer.sciezki.first().contains("wypozyczenie_id=gte." + m_zakopane->w->otwarte().front()->id()));
    }
};

QTEST_GUILESS_MAIN(TestOddzialy)
#include "test_oddzialy.moc"
