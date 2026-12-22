// Testy serwera WWW. Bazę udaje małe gniazdo, które na każde zapytanie odsyła
// przygotowany JSON – bez prawdziwej sieci.

#include <QtTest>

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>

#include "serwer_www.h"

class TestWww : public QObject {
    Q_OBJECT

private:
    // Udawana baza: liczy zapytania, może zwracać błąd
    class Baza : public QTcpServer {
    public:
        int zapytan = 0;
        bool blad = false;
        QByteArray ostatnie;

        Baza()
        {
            listen(QHostAddress::LocalHost);
            connect(this, &QTcpServer::newConnection, this, [this] {
                QTcpSocket* s = nextPendingConnection();
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, this, [this, s] {
                    ostatnie = s->readAll();
                    ++zapytan;
                    const QByteArray tresc = ostatnie.contains("/oddzialy?")
                        ? R"([{"id":"ZAKOPANE","nazwa":"Zakopane","adres":null}])"
                        : R"([{"oddzial":"ZAKOPANE","typ":"narty","rozmiar":"170","sztuk":2}])";
                    s->write(QByteArray(blad ? "HTTP/1.1 500 Error" : "HTTP/1.1 200 OK")
                             + "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                             + QByteArray::number(tresc.size()) + "\r\n\r\n" + tresc);
                    s->disconnectFromHost();
                });
            });
        }
    };

    std::unique_ptr<Baza> m_baza;
    std::unique_ptr<SerwerWww> m_serwer;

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

private slots:
    void init()
    {
        m_baza = std::make_unique<Baza>();
        m_serwer = std::make_unique<SerwerWww>(QString("http://127.0.0.1:%1/").arg(m_baza->serverPort()), "tajny-klucz",
                                               "<h1>Strona</h1>");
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
        QCOMPARE(dane["oddzialy"][0]["id"].toString(), QString("ZAKOPANE"));
        QCOMPARE(dane["dostepnosc"][0]["sztuk"].toInt(), 2);
        // Klucz idzie do bazy, nigdy do przeglądarki
        QVERIFY(m_baza->ostatnie.contains("tajny-klucz"));
        QVERIFY(!odpowiedz.contains("tajny-klucz"));

        // Drugie zapytanie z pamięci
        QCOMPARE(m_baza->zapytan, 2);
        QVERIFY(get("/api/dostepnosc").startsWith("HTTP/1.1 200"));
        QCOMPARE(m_baza->zapytan, 2);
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
        QCOMPARE(dane["dostepnosc"].toArray().size(), 1);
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
