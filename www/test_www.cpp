// Testy serwera WWW. Bazę udaje małe gniazdo, które na każde zapytanie odsyła
// przygotowany JSON – bez prawdziwej sieci. Cennik i oddziały – pliki w folderze tymczasowym.

#include <QtTest>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "dane/repozytorium_plikowe.h"
#include "serwer_www.h"

class TestWww : public QObject {
    Q_OBJECT

private:
    static QByteArray sztuka(const QString& typ, const QString& nazwa, const QJsonObject& cechy, const QString& stan)
    {
        return QJsonDocument(QJsonObject{{"typ", typ}, {"nazwa", nazwa}, {"cechy", cechy}, {"lokalizacja", "ZAKOPANE"},
                                         {"stan", stan}}).toJson(QJsonDocument::Compact);
    }

    // Udawana baza: liczy zapytania, może zwracać błąd; jak Supabase oddaje najwyżej 1000 sztuk naraz
    class Baza : public QTcpServer {
    public:
        int zapytan = 0;
        bool blad = false;
        QByteArray ostatnie;
        QByteArrayList sprzet{
            sztuka("narty", "Narty allmountain 170", {{"din", 8}, {"dlugosc", 170}}, "dostepny"),
            sztuka("narty", "Narty slalom 170", {{"din", 6}, {"dlugosc", 170}}, "dostepny"),
            sztuka("narty", "Narty junior 120", {{"din", 3}, {"dlugosc", 120}}, "wypozyczony"),
            sztuka("buty", "Buty narciarskie 42", {{"rozmiar", 42}}, "dostepny"),
            sztuka("buty", "Buty snowboardowe 42", {{"rozmiar", 42}}, "w_serwisie"),
            sztuka("kask", "Kask M", {{"rozmiar", "M"}}, "dostepny"),
        };

        Baza()
        {
            listen(QHostAddress::LocalHost);
            connect(this, &QTcpServer::newConnection, this, [this] {
                QTcpSocket* s = nextPendingConnection();
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, this, [this, s] {
                    ostatnie = s->readAll();
                    ++zapytan;
                    static const QRegularExpression wzorPorcji("&offset=(\\d+) ");
                    const int odWiersza = wzorPorcji.match(QString::fromLatin1(ostatnie)).captured(1).toInt();
                    const QByteArray tresc = ostatnie.contains("/oddzialy?")
                        ? QByteArray(R"([{"id":"KARPACZ","nazwa":"Karpacz","adres":null},{"id":"ZAKOPANE","nazwa":"Zakopane","adres":null}])")
                        : "[" + sprzet.mid(odWiersza, 1000).join(',') + "]";
                    s->write(QByteArray(blad ? "HTTP/1.1 500 Error" : "HTTP/1.1 200 OK")
                             + "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                             + QByteArray::number(tresc.size()) + "\r\n\r\n" + tresc);
                    s->disconnectFromHost();
                });
            });
        }
    };

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_pliki;
    std::unique_ptr<Baza> m_baza;
    std::unique_ptr<SerwerWww> m_serwer;

    void zapisz(const QString& plik, const QByteArray& tresc)
    {
        QFile f(m_folder->filePath(plik));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(tresc) == tresc.size());
    }

    // Wysyła surowe zapytanie i zwraca całą odpowiedź
    QByteArray zapytaj(const QByteArray& zapytanie)
    {
        QTcpSocket s;
        s.connectToHost(QHostAddress::LocalHost, m_serwer->port());
        s.write(zapytanie);
        QByteArray odpowiedz;
        connect(&s, &QTcpSocket::readyRead, &s, [&] { odpowiedz += s.readAll(); });
        [[maybe_unused]] const bool rozlaczono =
            QTest::qWaitFor([&] { return s.state() == QAbstractSocket::UnconnectedState; }, 5000);
        return odpowiedz + s.readAll();
    }

    QByteArray get(const QByteArray& sciezka) { return zapytaj("GET " + sciezka + " HTTP/1.1\r\nHost: x\r\n\r\n"); }

    static QJsonObject json(const QByteArray& odpowiedz)
    {
        return QJsonDocument::fromJson(odpowiedz.mid(odpowiedz.indexOf("\r\n\r\n") + 4)).object();
    }

    // Ile wolnych; -1 = nie ma takiego rozmiaru
    static int wolne(const QJsonObject& dane, const QString& rodzaj, const QString& rozmiar)
    {
        for (const QJsonValue& s : dane["sprzet"].toArray()) {
            if (s["rodzaj"].toString() == rodzaj && s["rozmiar"].toString() == rozmiar) return s["wolne"].toInt();
        }
        return -1;
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        zapisz("cennik.txt", "narty;60;300;80;400;1500;15;50;300\nkask;15;100;20;100;250\n");
        zapisz("komplety.txt", "Narty z kaskiem;narty+kask;10\n");
        zapisz("oplaty.txt", "zwrot_w_innym_oddziale;30\n");
        zapisz("oddzialy.txt", "ZAKOPANE;18 000 00 01;49.2968;19.9488;pn-pt 8:00-18:00\n");
        m_pliki = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), "brak");
        m_baza = std::make_unique<Baza>();
        m_serwer = std::make_unique<SerwerWww>(QString("http://127.0.0.1:%1/").arg(m_baza->serverPort()), "tajny-klucz",
                                               "<h1>Strona</h1>", *m_pliki);
        QVERIFY(m_serwer->uruchom(QHostAddress(QHostAddress::LocalHost), 0));
    }

    void strona()
    {
        const QByteArray odpowiedz = get("/");
        QVERIFY(odpowiedz.startsWith("HTTP/1.1 200 OK\r\n"));
        QVERIFY(odpowiedz.contains("text/html; charset=utf-8"));
        QVERIFY(odpowiedz.endsWith("<h1>Strona</h1>"));
        QCOMPARE(m_baza->zapytan, 0);
    }

    void dostepnosc()
    {
        const QByteArray odpowiedz = get("/api/dostepnosc?x=1");
        QVERIFY(odpowiedz.startsWith("HTTP/1.1 200"));
        const QJsonObject dane = json(odpowiedz);
        QVERIFY(dane["aktualne"].toBool());
        QCOMPARE(dane["oddzialy"].toArray().size(), 2);
        QCOMPARE(wolne(dane, "narty", "170"), 2);
        QCOMPARE(wolne(dane, "narty", "120"), 0);   // jest, ale wypożyczone
        QCOMPARE(wolne(dane, "buty-narciarskie", "42"), 1);
        QCOMPARE(wolne(dane, "buty-snowboardowe", "42"), 0);
        QCOMPARE(wolne(dane, "kask", "M"), 1);
        QCOMPARE(wolne(dane, "kask", "L"), -1);
        // Klucz idzie do bazy, nigdy do przeglądarki
        QVERIFY(m_baza->ostatnie.contains("tajny-klucz"));
        QVERIFY(!odpowiedz.contains("tajny-klucz"));

        // Drugie zapytanie z pamięci
        QCOMPARE(m_baza->zapytan, 2);
        QVERIFY(get("/api/dostepnosc").startsWith("HTTP/1.1 200"));
        QCOMPARE(m_baza->zapytan, 2);
    }

    // Ceny, komplety i informacje o oddziałach z plików
    void danePlikow()
    {
        m_serwer->ustawWaznosc(0);
        const QJsonObject dane = json(get("/api/dostepnosc"));
        QCOMPARE(dane["cennik"]["narty"]["dzien"].toDouble(), 60.0);
        QCOMPARE(dane["cennik"]["narty"]["kaucja"].toDouble(), 300.0);
        QCOMPARE(dane["komplety"][0]["typy"][1].toString(), QString("kask"));
        QCOMPARE(dane["komplety"][0]["rabat"].toDouble(), 10.0);
        QCOMPARE(dane["doplataZaZwrot"].toDouble(), 30.0);

        const QJsonValue karpacz = dane["oddzialy"][0], zakopane = dane["oddzialy"][1];
        QCOMPARE(zakopane["telefon"].toString(), QString("18 000 00 01"));
        QCOMPARE(zakopane["polozenie"][0].toDouble(), 49.2968);
        QCOMPARE(zakopane["godziny"].toArray().size(), 7);
        QCOMPARE(zakopane["godziny"][4][1].toString(), QString("18:00"));
        QVERIFY(zakopane["godziny"][5].isNull());
        // Oddział bez wpisu w pliku też jest na stronie, tylko bez tych informacji
        QCOMPARE(karpacz["nazwa"].toString(), QString("Karpacz"));
        QVERIFY(karpacz["godziny"].isUndefined() && karpacz["polozenie"].isUndefined());

        // Zmiana w pliku widoczna bez uruchamiania serwera od nowa; przy błędzie zostają poprzednie dane
        zapisz("oddzialy.txt", "ZAKOPANE;;;;pn-nd 7:00-21:00\n");
        QCOMPARE(json(get("/api/dostepnosc"))["oddzialy"][1]["godziny"][6][0].toString(), QString("7:00"));
        zapisz("oddzialy.txt", "ZAKOPANE;;;;codziennie\n");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("oddzialy.txt, linia 1"));
        const QJsonObject poBledzie = json(get("/api/dostepnosc"));
        QCOMPARE(poBledzie["oddzialy"][1]["godziny"][6][0].toString(), QString("7:00"));
        QVERIFY(poBledzie["aktualne"].toBool());
    }

    // Supabase oddaje najwyżej 1000 wierszy naraz – większy magazyn przychodzi częściami
    void duzyMagazyn()
    {
        m_baza->sprzet.clear();
        for (int i = 0; i < 2000; ++i) m_baza->sprzet << sztuka("narty", "Narty 170", {{"dlugosc", 170}}, "dostepny");
        m_baza->sprzet << sztuka("kijki", "Kijki 120", {{"dlugosc", 120}}, "dostepny");
        const QJsonObject dane = json(get("/api/dostepnosc"));
        QCOMPARE(wolne(dane, "narty", "170"), 2000);
        QCOMPARE(wolne(dane, "kijki", "120"), 1);
        QCOMPARE(m_baza->zapytan, 4);   // oddziały + trzy części sprzętu
    }

    void bazaNieOdpowiada()
    {
        m_serwer->ustawWaznosc(0);
        m_baza->blad = true;
        QVERIFY(get("/api/dostepnosc").startsWith("HTTP/1.1 503"));
        m_baza->blad = false;
        QVERIFY(json(get("/api/dostepnosc"))["aktualne"].toBool());
        // Po awarii zostają ostatnie dane, oznaczone jako nieaktualne
        m_baza->blad = true;
        const QJsonObject dane = json(get("/api/dostepnosc"));
        QVERIFY(!dane["aktualne"].toBool());
        QCOMPARE(wolne(dane, "narty", "170"), 2);
    }

    void zleZapytania()
    {
        QVERIFY(get("/../secrets.txt").startsWith("HTTP/1.1 404"));
        QVERIFY(zapytaj("POST /api/dostepnosc HTTP/1.1\r\nContent-Length: 0\r\n\r\n").startsWith("HTTP/1.1 405"));
        QVERIFY(zapytaj("bzdura\r\n\r\n").startsWith("HTTP/1.1 400"));
        QVERIFY(zapytaj("GET / HTTP/1.1\r\nX: " + QByteArray(9000, 'a')).startsWith("HTTP/1.1 431"));
        const QByteArray head = zapytaj("HEAD / HTTP/1.1\r\n\r\n");
        QVERIFY(head.startsWith("HTTP/1.1 200") && head.endsWith("\r\n\r\n"));
        QCOMPARE(m_baza->zapytan, 0);
    }
};

QTEST_GUILESS_MAIN(TestWww)
#include "test_www.moc"
