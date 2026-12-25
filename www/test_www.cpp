// Testy strony WWW. Bazę i serwer poczty udają małe gniazda na tym komputerze – bez prawdziwej sieci.
// Cennik, oddziały i dane firmy – pliki w folderze tymczasowym.

#include <QtTest>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QUuid>

#include "baza.h"
#include "dane/repozytorium_plikowe.h"
#include "konta.h"
#include "mapa.h"
#include "passkey.h"
#include "poczta.h"
#include "rezerwacje.h"
#include "serwer_www.h"
#include "stany.h"
#include "strony.h"

#ifdef Z_OPENSSL
#include <openssl/evp.h>
#include <openssl/x509.h>

// Udawany telefon: ma klucz prywatny i podpisuje tak jak prawdziwy
struct Telefon {
    EVP_PKEY* klucz = EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "P-256");
    QByteArray id = QByteArray(20, 'k');
    quint32 licznik = 0;
    QByteArray strona = "http://localhost", domena = "localhost";
    char znaczniki = 0x05;

    Telefon() = default;
    Telefon(const Telefon&) = delete;
    Telefon& operator=(const Telefon&) = delete;
    ~Telefon() { EVP_PKEY_free(klucz); }

    static QString tekst(const QByteArray& b) { return QString::fromLatin1(b.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)); }
    QByteArray klient(const QByteArray& rodzaj, const QString& wyzwanie) const
    {
        return "{\"type\":\"webauthn." + rodzaj + "\",\"challenge\":\"" + wyzwanie.toLatin1() + "\",\"origin\":\"" + strona + "\"}";
    }
    QByteArray urzadzenie(char dodatkowe = 0) const
    {
        QByteArray licz(4, 0);
        qToBigEndian(licznik, licz.data());
        return QCryptographicHash::hash(domena, QCryptographicHash::Sha256) + char(znaczniki | dodatkowe) + licz;
    }
    QJsonObject nowy(const QString& wyzwanie) const
    {
        unsigned char* der = nullptr;
        const int ile = i2d_PUBKEY(klucz, &der);
        const QByteArray publiczny(reinterpret_cast<char*>(der), ile);
        OPENSSL_free(der);
        return {{"klient", tekst(klient("create", wyzwanie))}, {"nazwa", "telefon"}, {"klucz", tekst(publiczny)},
                {"urzadzenie", tekst(urzadzenie(0x40) + QByteArray(16, 0) + QByteArray(1, 0) + char(id.size()) + id + "reszta")}};
    }
    QJsonObject logowanie(const QString& wyzwanie) const
    {
        const QByteArray k = klient("get", wyzwanie), u = urzadzenie(), dane = u + QCryptographicHash::hash(k, QCryptographicHash::Sha256);
        EVP_MD_CTX* c = EVP_MD_CTX_new();
        size_t ile = 200;
        QByteArray podpis(200, 0);
        EVP_DigestSignInit(c, nullptr, EVP_sha256(), nullptr, klucz);
        EVP_DigestSign(c, reinterpret_cast<unsigned char*>(podpis.data()), &ile, reinterpret_cast<const unsigned char*>(dane.constData()), size_t(dane.size()));
        EVP_MD_CTX_free(c);
        return {{"id", tekst(id)}, {"klient", tekst(k)}, {"urzadzenie", tekst(u)}, {"podpis", tekst(podpis.left(qsizetype(ile)))}};
    }
};
#endif

class TestWww : public QObject {
    Q_OBJECT

private:
    static QString dzien(int zaIle) { return Stany::dzis().addDays(zaIle).toString(Qt::ISODate); }

    // Udawana baza Supabase: tabele w pamięci, filtry „=eq.” i „=gte.”, najwyżej 1000 wierszy naraz
    class UdawanaBaza : public QTcpServer {
    public:
        QMap<QString, QJsonArray> tabele;
        QStringList zapytania;
        bool blad = false;
        QString zepsuta;        // tabela, która teraz nie odpowiada
        bool bezKont = false;   // baza sprzed wersji 1.6.0

        UdawanaBaza()
        {
            tabele["oddzialy"] = {QJsonObject{{"id", "KARPACZ"}, {"nazwa", "Karpacz"}, {"adres", QJsonValue()}},
                                  QJsonObject{{"id", "ZAKOPANE"}, {"nazwa", "Zakopane"}, {"adres", "ul. Krupówki 1"}}};
            dodajSprzet("narty", "Narty allmountain 170", {{"din", 8}, {"dlugosc", 170}}, "dostepny");
            dodajSprzet("narty", "Narty slalom 170", {{"din", 6}, {"dlugosc", 170}}, "dostepny");
            dodajSprzet("narty", "Narty junior 120", {{"din", 3}, {"dlugosc", 120}}, "wypozyczony");
            dodajSprzet("buty", "Buty narciarskie 42", {{"rozmiar", 42}}, "dostepny");
            dodajSprzet("buty", "Buty snowboardowe 42", {{"rozmiar", 42}}, "w_serwisie");
            dodajSprzet("kask", "Kask M", {{"rozmiar", "M"}}, "dostepny");
            listen(QHostAddress::LocalHost);
            connect(this, &QTcpServer::newConnection, this, [this] {
                QTcpSocket* s = nextPendingConnection();
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, this, [this, s, dane = QByteArray()]() mutable {
                    dane += s->readAll();
                    static const QRegularExpression wzorDlugosci("content-length: (\\d+)", QRegularExpression::CaseInsensitiveOption);
                    const qsizetype tresc = dane.indexOf("\r\n\r\n") + 4;
                    if (tresc < 4 || dane.size() < tresc + wzorDlugosci.match(QString::fromLatin1(dane)).captured(1).toInt()) return;
                    int kod = 200;
                    const QByteArray wynik = QJsonDocument(odpowiedz(dane, dane.mid(tresc), kod)).toJson();
                    s->write("HTTP/1.1 " + QByteArray::number(kod) + " x\r\nContent-Type: application/json\r\nConnection: close\r\n"
                             "Content-Length: " + QByteArray::number(wynik.size()) + "\r\n\r\n" + wynik);
                    s->disconnectFromHost();
                });
            });
        }

        QString dodajSprzet(const QString& typ, const QString& nazwa, const QJsonObject& cechy, const QString& stan)
        {
            const QString uid = QString::number(tabele["sprzet"].size());
            tabele["sprzet"].append(QJsonObject{{"uid", uid}, {"typ", typ}, {"nazwa", nazwa}, {"cechy", cechy},
                                                {"lokalizacja", "ZAKOPANE"}, {"stan", stan}});
            return uid;
        }

        void wypozyczone(const QString& uid, int zwrotZaIleDni)
        {
            tabele["pozycje_wypozyczenia"].append(QJsonObject{
                {"uid", uid}, {"wypozyczenia", QJsonObject{{"data_do", dzien(zwrotZaIleDni) + "T12:00:00+01:00"}}}});
        }

        QStringList bylo(const QString& poczatek) const { return zapytania.filter(QRegularExpression('^' + poczatek)); }

    private:
        QJsonArray odpowiedz(const QByteArray& zapytanie, const QByteArray& tresc, int& kod)
        {
            const QStringList pierwsza = QString::fromLatin1(zapytanie.left(zapytanie.indexOf('\r'))).split(' ');
            const QString tabela = pierwsza[1].section("/rest/v1/", 1).section('?', 0, 0);
            const QUrlQuery parametry(pierwsza[1].section('?', 1));
            zapytania << pierwsza[0] + ' ' + tabela;
            // Klucz tajny działa tylko bez podpisu przeglądarki (domyślny podpis Qt to „Mozilla/5.0”)
            if (blad || tabela == zepsuta || !zapytanie.contains("sb_secret_test") || zapytanie.contains("Mozilla")) kod = 500;
            if (bezKont && (tabela == "konta" || tabela == "rezerwacje")) kod = 404;
            if (kod != 200) return {};

            const auto pasuje = [&](const QJsonValue& wiersz) {
                for (const auto& [pole, warunek] : parametry.queryItems(QUrl::FullyDecoded)) {
                    const QString wartosc = wiersz[pole].toVariant().toString();
                    if (warunek.startsWith("eq.") && wartosc != warunek.mid(3)) return false;
                    if (warunek.startsWith("gte.") && wartosc < warunek.mid(4)) return false;
                }
                return true;
            };
            QJsonObject zmiany = QJsonDocument::fromJson(tresc).object();
            QJsonArray wynik, zostaje;
            if (pierwsza[0] == "POST") {
                for (const QJsonValue& konto : std::as_const(tabele["konta"])) {
                    if (tabela == "konta" && konto["email"] == zmiany["email"]) {
                        kod = 409;
                        return {};
                    }
                }
                if (tabela == "klucze_dostepu") {   // numer nadaje urządzenie
                    tabele[tabela].append(zmiany);
                    return {zmiany};
                }
                zmiany["id"] = tabela == "konta" ? QUuid::createUuid().toString(QUuid::WithoutBraces)
                                                 : QString("R-%1").arg(100001 + tabele[tabela].size());
                if (tabela == "rezerwacje") zmiany["status"] = "nowa";
                tabele[tabela].append(zmiany);
                return {zmiany};
            }
            for (const QJsonValue& w : std::as_const(tabele[tabela])) {
                QJsonObject wiersz = w.toObject();
                if (pasuje(wiersz)) {
                    if (pierwsza[0] == "PATCH") {
                        for (auto i = zmiany.begin(); i != zmiany.end(); ++i) wiersz[i.key()] = i.value();
                    }
                    if (tabela == "klucze_dostepu" && parametry.queryItemValue("select").contains("konta(")) {
                        for (const QJsonValue& konto : std::as_const(tabele["konta"])) {
                            if (konto["id"] == wiersz["konto"]) wiersz["konta"] = konto;
                        }
                    }
                    wynik.append(wiersz);
                    if (pierwsza[0] == "DELETE") continue;
                }
                zostaje.append(wiersz);
            }
            tabele[tabela] = zostaje;
            if (pierwsza[0] != "GET") return wynik;
            QJsonArray czesc;
            const qsizetype od = parametry.queryItemValue("offset").toInt();
            for (qsizetype i = od; i < std::min(wynik.size(), od + 1000); ++i) czesc.append(wynik[i]);
            return czesc;
        }
    };

    // Udawana poczta: pamięta wiadomości; domyślnie jak wersja pokazowa – bez wysyłania
    class UdawanaPoczta : public Poczta {
    public:
        bool dziala = false;
        QStringList tresci;

        bool wysyla() const override { return dziala; }
        void wyslij(const QString& adres, const QString& temat, const QString& tresc) override
        {
            tresci << adres + '\n' + temat + '\n' + tresc;
        }
        QString kod() const { return tresci.last().section('#', 1).section('\n', 0, 0); }   // z linku w wiadomości
    };

    struct Wynik {
        int kod = 0;
        QByteArray naglowki;
        QByteArray tresc;

        QJsonObject json() const { return QJsonDocument::fromJson(tresc).object(); }
        QString blad() const { return json()["blad"].toString(); }
        QByteArray sesja() const
        {
            static const QRegularExpression wzor("Set-Cookie: (sesja=[^;]*)");
            return wzor.match(QString::fromLatin1(naglowki)).captured(1).toLatin1();
        }
    };

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RepozytoriumPlikowe> m_pliki;
    std::unique_ptr<UdawanaBaza> m_udawana;
    std::unique_ptr<UdawanaPoczta> m_poczta;
    std::unique_ptr<Baza> m_baza;
    std::unique_ptr<Stany> m_stany;
    std::unique_ptr<Konta> m_konta;
    std::unique_ptr<Passkey> m_passkey;
    std::unique_ptr<Rezerwacje> m_rezerwacje;
    std::unique_ptr<Mapa> m_mapa;
    std::unique_ptr<Strony> m_strony;
    std::unique_ptr<SerwerWww> m_serwer;

    void zapisz(const QString& plik, const QByteArray& tresc)
    {
        QFile f(m_folder->filePath(plik));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(tresc) == tresc.size());
    }

    // Wysyła surowe zapytanie i czeka na całą odpowiedź
    Wynik zapytaj(const QByteArray& zapytanie)
    {
        QTcpSocket s;
        QEventLoop petla;
        connect(&s, &QTcpSocket::disconnected, &petla, &QEventLoop::quit);
        QTimer::singleShot(10000, &petla, &QEventLoop::quit);
        s.connectToHost(QHostAddress::LocalHost, m_serwer->port());
        s.write(zapytanie);
        petla.exec();
        const QByteArray dane = s.readAll();
        const qsizetype koniec = dane.indexOf("\r\n\r\n");
        return {dane.mid(9, 3).toInt(), dane.left(koniec), dane.mid(koniec + 4)};
    }

    Wynik get(const QByteArray& sciezka, const QByteArray& dodatkowe = {})
    {
        return zapytaj("GET " + sciezka + " HTTP/1.1\r\nHost: localhost\r\n" + dodatkowe + "\r\n");
    }

    static QByteArray zapytaniePost(const QByteArray& sciezka, const QJsonObject& dane, const QByteArray& sesja)
    {
        const QByteArray tresc = QJsonDocument(dane).toJson(QJsonDocument::Compact);
        return "POST " + sciezka + " HTTP/1.1\r\nHost: localhost\r\nOrigin: http://localhost\r\nContent-Type: application/json\r\n"
               "Cookie: x=1; " + sesja + "\r\nContent-Length: " + QByteArray::number(tresc.size()) + "\r\n\r\n" + tresc;
    }
    Wynik post(const QByteArray& sciezka, const QJsonObject& dane, const QByteArray& sesja = {})
    {
        return zapytaj(zapytaniePost(sciezka, dane, sesja));
    }

    static QJsonObject noweKonto(const QString& email)
    {
        return {{"email", email}, {"haslo", "dobre haslo"}, {"imie", "Anna"}, {"nazwisko", "Kowalska"},
                {"telefon", "600 100 200"}, {"zgoda", true}};
    }
    static QJsonObject koszyk(const QJsonArray& pozycje, int od = 1, int dni = 1, const QString& oddzial = "ZAKOPANE")
    {
        return {{"oddzial", oddzial}, {"od", dzien(od)}, {"dni", dni}, {"pozycje", pozycje}};
    }
    static QJsonObject rzecz(const QString& rodzaj, const QString& rozmiar) { return {{"rodzaj", rodzaj}, {"rozmiar", rozmiar}}; }

    QJsonValue wiersz(const QString& tabela) const { return m_udawana->tabele.value(tabela).first(); }

    // Ile wolnych; -1 = nie ma takiego rozmiaru
    int wolne(const QString& rodzaj, const QString& rozmiar, int od = 0, int dni = 1)
    {
        const QJsonObject dane = get("/api/stany?od=" + dzien(od).toLatin1() + "&dni=" + QByteArray::number(dni)).json();
        for (const QJsonValue& s : dane["sprzet"].toArray()) {
            if (s["rodzaj"].toString() == rodzaj && s["rozmiar"].toString() == rozmiar) return s["wolne"].toInt();
        }
        return -1;
    }

private slots:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        zapisz("cennik.txt", "narty;60;300;80;400;1500;15;50;300\nkask;15;100;20;100;250;4;12;75\nbuty;30;150;40;150;500;8;25;150\n");
        zapisz("komplety.txt", "Narty z kaskiem;narty+kask;10\n");
        zapisz("oplaty.txt", "zwrot_w_innym_oddziale;30\n");
        zapisz("oddzialy.txt", "ZAKOPANE;18 000 00 01;49.2968;19.9488;pn-nd 8:00-18:00\n");
        m_pliki = std::make_unique<RepozytoriumPlikowe>(m_folder->path(), "brak");
        m_udawana = std::make_unique<UdawanaBaza>();
        m_poczta = std::make_unique<UdawanaPoczta>();
        m_baza = std::make_unique<Baza>(QString("http://127.0.0.1:%1/").arg(m_udawana->serverPort()), "sb_secret_test");
        m_stany = std::make_unique<Stany>(*m_baza, *m_pliki);
        m_stany->ustawWaznosc(0);
        m_konta = std::make_unique<Konta>(*m_baza, *m_poczta, "http://localhost", "2026-12-01");
        m_passkey = std::make_unique<Passkey>(*m_baza, *m_konta, *m_poczta, "http://localhost");
        m_rezerwacje = std::make_unique<Rezerwacje>(*m_baza, *m_stany, *m_konta, *m_poczta);
        m_mapa = std::make_unique<Mapa>("", m_folder->filePath("mapa"));
        m_strony = std::make_unique<Strony>(":/strona", m_folder->filePath("firma.txt"));
        m_serwer = std::make_unique<SerwerWww>();
        for (Obsluga* czesc : std::initializer_list<Obsluga*>{m_stany.get(), m_konta.get(), m_passkey.get(), m_rezerwacje.get(), m_mapa.get(),
                                                              m_strony.get()}) {
            m_serwer->dodaj(*czesc);
        }
        QVERIFY(m_serwer->uruchom(QHostAddress(QHostAddress::LocalHost), 0));
    }

    // ------------------------------------------------------------------ strony i dokumenty

    void strony()
    {
        const Wynik glowna = get("/?x=1");
        QCOMPARE(glowna.kod, 200);
        QVERIFY(glowna.naglowki.contains("text/html; charset=utf-8"));
        QVERIFY(glowna.naglowki.contains("Content-Security-Policy: default-src 'self'"));
        QVERIFY(glowna.tresc.contains("id=\"mapa\""));
        for (const char* adres : {"/stany", "/stany/narty/170", "/cennik", "/rezerwacja", "/konto", "/konto/nowe-haslo", "/regulamin",
                                  "/prywatnosc", "/cookies", "/reklamacje", "/dostepnosc", "/kontakt", "/pytania", "/stany/komplet"}) {
            const Wynik strona = get(adres);
            QCOMPARE(strona.kod, 200);
            QVERIFY2(strona.tresc.contains("<h1") || strona.tresc.contains("id=\"widok\""), adres);
            QVERIFY2(!strona.tresc.contains("{{"), adres);   // każde pole ma wartość albo „uzupełnij”
            // Zabezpieczenia strony wyłączają style i skrypty wpisane w HTML
            QVERIFY2(!strona.tresc.contains(" style=\"") && !strona.tresc.contains(" onclick="), adres);
        }
        QVERIFY(get("/cennik").tresc.contains("<a href=\"/cennik\" aria-current=\"page\">"));
        QVERIFY(get("/stany/narty").tresc.contains("<a href=\"/stany\" aria-current=\"page\">"));
        QCOMPARE(get("/nie-ma").kod, 404);
        QCOMPARE(get("/regulamin/nie-ma").kod, 404);
        QVERIFY(m_udawana->zapytania.isEmpty());

        // Motyw ustawia się przed stylami, inaczej ciemna strona błyskałaby na jasno
        const QByteArray start = get("/").tresc;
        QVERIFY(start.contains("<select id=\"motyw\""));
        QVERIFY(start.contains("src=\"/motyw.js\"") && start.indexOf("/motyw.js") < start.indexOf("/styl.css"));
        QCOMPARE(get("/motyw.js").kod, 200);

        // Skrypty i style: przeglądarka pyta tylko, czy plik się zmienił
        const Wynik styl = get("/styl.css");
        QCOMPARE(styl.kod, 200);
        QVERIFY(styl.naglowki.contains("text/css"));
        const QByteArray wersja = styl.naglowki.mid(styl.naglowki.indexOf("ETag: ") + 6, 42);
        QCOMPARE(get("/styl.css", "If-None-Match: " + wersja + "\r\n").kod, 304);
    }

    void daneFirmy()
    {
        QVERIFY(get("/").tresc.contains("Wersja pokazowa"));
        QVERIFY(get("/regulamin").tresc.contains("NIP <mark>[uzupełnij: NIP]</mark>"));
        // Liczby w regulaminie są z programu
        QVERIFY(get("/regulamin").tresc.contains(QString("najwyżej %1 rzeczy").arg(Stany::MAKS_RZECZY).toUtf8()));

        zapisz("firma.txt", "nazwa=Narty & Spółka\nadres=ul. Testowa 1\nnip=000-000-00-00\nemail=a@example.com\ntelefon=1\n");
        QVERIFY(!get("/").tresc.contains("Wersja pokazowa"));
        QVERIFY(get("/prywatnosc").tresc.contains("Administratorem danych jest Narty &amp; Spółka, ul. Testowa 1"));
    }

    // ------------------------------------------------------------------ stany magazynowe i ceny

    void stany()
    {
        m_stany->ustawWaznosc(60000);
        const Wynik wynik = get("/api/stany");
        QCOMPARE(wynik.kod, 200);
        const QJsonObject dane = wynik.json();
        QVERIFY(dane["aktualne"].toBool() && dane["konta"].toBool());
        QCOMPARE(dane["od"].toString(), dzien(0));
        QCOMPARE(dane["oddzialy"].toArray().size(), 2);
        QCOMPARE(wolne("narty", "170"), 2);
        QCOMPARE(wolne("narty", "120"), 0);   // jest, ale wypożyczone
        QCOMPARE(wolne("buty-narciarskie", "42"), 1);
        QCOMPARE(wolne("buty-snowboardowe", "42"), 0);
        QCOMPARE(wolne("kask", "M"), 1);
        QCOMPARE(wolne("kask", "L"), -1);
        QVERIFY(!wynik.tresc.contains("sb_secret_test"));
        QCOMPARE(m_udawana->zapytania.size(), 4);   // wszystkie odpowiedzi z jednego pobrania

        // Miniony, za daleki albo błędny termin = od dziś; liczba dni w granicach
        QCOMPARE(get("/api/stany?od=2020-01-01&dni=99").json()["od"].toString(), dzien(0));
        QCOMPARE(get("/api/stany?od=bzdura&dni=99").json()["dni"].toInt(), Stany::MAKS_DNI);
    }

    // Ile jest wolnych w wybranym terminie: wypożyczone wracają, zarezerwowane czekają
    void terminy()
    {
        m_udawana->wypozyczone("2", 3);   // narty 120 wracają za trzy dni
        QCOMPARE(wolne("narty", "120", 1, 1), 0);
        QCOMPARE(wolne("narty", "120", 3, 1), 0);   // dzień zwrotu jeszcze się nie liczy
        QCOMPARE(wolne("narty", "120", 4, 1), 1);

        m_udawana->wypozyczone(m_udawana->dodajSprzet("kijki", "Kijki 120", {{"dlugosc", 120}}, "wypozyczony"), -1);
        QCOMPARE(wolne("kijki", "120", 10, 1), 0);   // spóźnione – nie wiadomo, kiedy wrócą

        m_udawana->tabele["rezerwacje"].append(QJsonObject{
            {"id", "R-1"}, {"konto", "k"}, {"oddzial", "ZAKOPANE"}, {"data_od", dzien(5)}, {"data_do", dzien(7)}, {"status", "nowa"},
            {"pozycje", QJsonArray{rzecz("narty", "170")}}});
        QCOMPARE(wolne("narty", "170", 3, 1), 2);
        QCOMPARE(wolne("narty", "170", 3, 2), 1);   // zwrot w dniu, gdy zaczyna się rezerwacja
        QCOMPARE(wolne("narty", "170", 6, 5), 1);
        QCOMPARE(wolne("narty", "170", 8, 1), 2);
    }

    // Ceny, komplety i informacje o oddziałach z plików
    void danePlikow()
    {
        const QJsonObject dane = get("/api/stany").json();
        QCOMPARE(dane["cennik"]["narty"]["dzien"].toDouble(), 60.0);
        QCOMPARE(dane["cennik"]["narty"]["zgubienie"].toDouble(), 1500.0);
        QCOMPARE(dane["komplety"][0]["typy"][1].toString(), QString("kask"));
        QCOMPARE(dane["komplety"][0]["rabat"].toDouble(), 10.0);
        QCOMPARE(dane["oplaty"]["zwrot"].toDouble(), 30.0);

        const QJsonValue karpacz = dane["oddzialy"][0], zakopane = dane["oddzialy"][1];
        QCOMPARE(zakopane["telefon"].toString(), QString("18 000 00 01"));
        QCOMPARE(zakopane["polozenie"][0].toDouble(), 49.2968);
        QCOMPARE(zakopane["godziny"].toArray().size(), 7);
        QCOMPARE(zakopane["godziny"][4][1].toString(), QString("18:00"));
        // Oddział bez wpisu w pliku też jest na stronie, tylko bez tych informacji
        QCOMPARE(karpacz["nazwa"].toString(), QString("Karpacz"));
        QVERIFY(karpacz["godziny"].isUndefined() && karpacz["polozenie"].isUndefined());

        // Zmiana w pliku widoczna bez uruchamiania serwera od nowa; przy błędzie zostają poprzednie dane
        zapisz("oddzialy.txt", "ZAKOPANE;;;;pn-pt 7:00-21:00\n");
        const QJsonValue godziny = get("/api/stany").json()["oddzialy"][1]["godziny"];
        QCOMPARE(godziny[0][0].toString(), QString("7:00"));
        QVERIFY(godziny[6].isNull());
        zapisz("oddzialy.txt", "ZAKOPANE;;;;codziennie\n");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("oddzialy.txt, linia 1"));
        const QJsonObject poBledzie = get("/api/stany").json();
        QCOMPARE(poBledzie["oddzialy"][1]["godziny"][0][0].toString(), QString("7:00"));
        QVERIFY(poBledzie["aktualne"].toBool());
    }

    void wycena()
    {
        const QJsonArray komplet{rzecz("narty", "170"), rzecz("kask", "M")};
        // Najbliższy poniedziałek od jutra: jeden dzień po stawce dziennej, z rabatem za komplet
        int poniedzialek = 1;
        while (Stany::dzis().addDays(poniedzialek).dayOfWeek() != 1) ++poniedzialek;
        QJsonValue w = post("/api/wycena", koszyk(komplet, poniedzialek)).json();
        QCOMPARE(w["pozycje"][0]["opis"].toString(), QString("Narty 170 cm"));
        QCOMPARE(w["pozycje"][0]["cena"].toDouble(), 60.0);
        QCOMPARE(w["rabat"].toDouble(), 7.5);
        QCOMPARE(w["cena"].toDouble(), 67.5);
        QCOMPARE(w["kaucja"].toDouble(), 400.0);
        QCOMPARE(w["komplety"][0].toString(), QString("Narty z kaskiem"));
        QCOMPARE(w["zwrot"].toString(), dzien(poniedzialek + 1));
        QCOMPARE(w["przeszkoda"].toString(), QString());

        // Weekend i cały tydzień: sama wybiera się najtańsza taryfa
        const QJsonArray narty{rzecz("narty", "170")};
        w = post("/api/wycena", koszyk(narty, poniedzialek + 5, 2)).json();
        QCOMPARE(w["cena"].toDouble(), 100.0);
        QCOMPARE(w["taryfa"].toString(), QString("Stawka weekendowa"));
        QCOMPARE(post("/api/wycena", koszyk(narty, poniedzialek, 7)).json()["cena"].toDouble(), 300.0);

        // Czego brakuje w którym oddziale; druga taka sama rzecz to druga sztuka
        w = post("/api/wycena", koszyk({rzecz("kask", "M"), rzecz("kask", "M")}, 1, 1, "")).json();
        QCOMPARE(w["braki"]["ZAKOPANE"].toArray(), QJsonArray{"Kask M"});
        QCOMPARE(w["braki"]["KARPACZ"].toArray().size(), 2);
        QCOMPARE(w["przeszkoda"].toString(), QString("Wybierz oddział."));

        for (const QJsonObject& zly : {koszyk({}), koszyk(narty, -1), koszyk(narty, 1, 0), koszyk(narty, 1, Stany::MAKS_DNI + 1),
                                       koszyk(narty, Stany::MAKS_NAPRZOD + 1), koszyk({rzecz("sanki", "1")}), QJsonObject{}}) {
            QCOMPARE(post("/api/wycena", zly).kod, 400);
        }
        QJsonArray zaDuzo;
        for (int i = 0; i <= Stany::MAKS_RZECZY; ++i) zaDuzo.append(rzecz("narty", "170"));
        QCOMPARE(post("/api/wycena", koszyk(zaDuzo)).kod, 400);
    }

    // Supabase oddaje najwyżej 1000 wierszy naraz – większy magazyn przychodzi częściami
    void duzyMagazyn()
    {
        m_udawana->tabele["sprzet"] = {};
        for (int i = 0; i < 2000; ++i) m_udawana->dodajSprzet("narty", "Narty 170", {{"dlugosc", 170}}, "dostepny");
        m_udawana->dodajSprzet("kijki", "Kijki 120", {{"dlugosc", 120}}, "dostepny");
        m_stany->ustawWaznosc(60000);
        QCOMPARE(wolne("narty", "170"), 2000);
        QCOMPARE(wolne("kijki", "120"), 1);
        QCOMPARE(m_udawana->bylo("GET sprzet").size(), 3);
    }

    void bazaNieOdpowiada()
    {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Baza \\(oddzialy\\): 500"));
        m_udawana->blad = true;
        QCOMPARE(get("/api/stany").kod, 503);
        m_udawana->blad = false;
        QVERIFY(get("/api/stany").json()["aktualne"].toBool());
        // Po awarii zostają ostatnie dane, oznaczone jako nieaktualne
        m_udawana->blad = true;
        QVERIFY(!get("/api/stany").json()["aktualne"].toBool());
        QCOMPARE(wolne("narty", "170"), 2);
    }

    // Na bazie bez tabel kont strona działa, tylko nie ma rezerwacji
    void bazaBezKont()
    {
        m_udawana->bezKont = true;
        const QJsonObject dane = get("/api/stany").json();
        QVERIFY(dane["aktualne"].toBool() && !dane["konta"].toBool());
        QCOMPARE(wolne("narty", "170"), 2);
        QCOMPARE(post("/api/konto/zaloz", noweKonto("a@example.com")).kod, 503);
    }

    // ------------------------------------------------------------------ konta

    void hasla()
    {
        const QString skrot = Konta::skrotHasla("zażółć gęślą");
        QVERIFY(!skrot.contains("za") || !skrot.contains("jaźń"));
        QVERIFY(skrot != Konta::skrotHasla("zażółć gęślą"));   // za każdym razem inna sól
        QVERIFY(Konta::pasujeHaslo("zażółć gęślą", skrot));
        QVERIFY(!Konta::pasujeHaslo("zażółć gęśla", skrot));
        QVERIFY(!Konta::pasujeHaslo("", ""));
    }

    void konto()
    {
        const Wynik zalozone = post("/api/konto/zaloz", noweKonto(" Anna@Example.com "));
        QCOMPARE(zalozone.kod, 200);
        const QByteArray sesja = zalozone.sesja();
        QVERIFY(sesja.size() > 40);
        QVERIFY(zalozone.naglowki.contains("HttpOnly; SameSite=Strict"));
        QCOMPARE(wiersz("konta")["email"].toString(), QString("anna@example.com"));
        QCOMPARE(wiersz("konta")["regulamin"].toString(), QString("2026-12-01"));
        QVERIFY(!wiersz("konta")["haslo"].toString().contains("dobre haslo"));

        QCOMPARE(QJsonValue(get("/api/konto", "Cookie: " + sesja + "\r\n").json())["konto"]["imie"].toString(), QString("Anna"));
        QVERIFY(get("/api/konto").json()["konto"].isNull());
        QVERIFY(get("/api/konto/moje-dane", "Cookie: " + sesja + "\r\n").naglowki.contains("moje-dane.json"));
        QCOMPARE(get("/api/konto/moje-dane").kod, 401);

        QCOMPARE(post("/api/konto/zmien", {{"imie", "Ania"}, {"nazwisko", "Nowak"}, {"telefon", "+48 600-100-201"}}, sesja).kod, 200);
        QCOMPARE(wiersz("konta")["nazwisko"].toString(), QString("Nowak"));
        QCOMPARE(post("/api/konto/zmien", {{"imie", ""}, {"nazwisko", "Nowak"}, {"telefon", "600100200"}}, sesja).kod, 400);

        QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "zle haslo"}}).blad(),
                 QString("Zły adres e-mail albo hasło."));
        QCOMPARE(post("/api/konto/zaloguj", {{"email", "nikt@example.com"}, {"haslo", "zle haslo"}}).blad(),
                 QString("Zły adres e-mail albo hasło."));
        const QByteArray druga = post("/api/konto/zaloguj", {{"email", "ANNA@example.com"}, {"haslo", "dobre haslo"}}).sesja();

        // Nowe hasło wylogowuje inne urządzenia
        QCOMPARE(post("/api/konto/zmien-haslo", {{"haslo", "zle haslo"}, {"nowe", "nowe haslo 1"}}, sesja).kod, 403);
        const QByteArray poZmianie = post("/api/konto/zmien-haslo", {{"haslo", "dobre haslo"}, {"nowe", "nowe haslo 1"}}, sesja).sesja();
        QVERIFY(get("/api/konto", "Cookie: " + druga + "\r\n").json()["konto"].isNull());
        QVERIFY(get("/api/konto", "Cookie: " + poZmianie + "\r\n").json()["konto"].isObject());

        QCOMPARE(post("/api/konto/wyloguj", {}, poZmianie).kod, 200);
        QVERIFY(get("/api/konto", "Cookie: " + poZmianie + "\r\n").json()["konto"].isNull());

        // Usunięcie konta wymaga hasła i naprawdę kasuje dane
        const QByteArray trzecia = post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "nowe haslo 1"}}).sesja();
        QCOMPARE(post("/api/konto/usun", {{"haslo", "zle haslo"}}, trzecia).kod, 403);
        QCOMPARE(post("/api/konto/usun", {{"haslo", "nowe haslo 1"}}, trzecia).kod, 200);
        QVERIFY(m_udawana->tabele["konta"].isEmpty());
        QVERIFY(get("/api/konto", "Cookie: " + trzecia + "\r\n").json()["konto"].isNull());
    }

    void zleKonta()
    {
        const QList<QPair<QString, QJsonValue>> zle{{"email", "to nie adres"}, {"haslo", "krotkie"}, {"imie", " "},
                                                    {"telefon", "123"}, {"zgoda", false}};
        for (const auto& [pole, wartosc] : zle) {
            QJsonObject dane = noweKonto("anna@example.com");
            dane[pole] = wartosc;
            QCOMPARE(post("/api/konto/zaloz", dane).kod, 400);
        }
        QVERIFY(m_udawana->tabele["konta"].isEmpty());
        QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).kod, 200);
        QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).kod, 409);

        // Łatwe do zgadnięcia
        for (const char* haslo : {"1234567890", "0987654321", "aaaaaaaaaaaa", "haslo12345", "Qwertyuiop1!", "anna1234567", "anna@example.com"}) {
            QVERIFY2(!Konta::bladHasla(haslo, "anna@example.com").isEmpty(), haslo);
        }
        for (const char* haslo : {"dobre haslo", "kot lubi deszcz", "Xk29!pqLm3"}) QCOMPARE(Konta::bladHasla(haslo, "anna@example.com"), QString());

        // Zgadywanie hasła kończy się po pięciu próbach, nawet gdy następne jest dobre
        for (int i = 0; i < 5; ++i) QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "zle"}}).kod, 403);
        QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "dobre haslo"}}).kod, 429);
    }

    // Gdy strona wysyła pocztę, konto działa dopiero po kliknięciu linku
    void wiadomosci()
    {
        m_poczta->dziala = true;
        const QJsonObject dobre{{"email", "anna@example.com"}, {"haslo", "dobre haslo"}};
        QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).json()["wyslano"].toString(), QString("anna@example.com"));
        QVERIFY(m_poczta->tresci.last().contains("http://localhost/konto/potwierdz#"));
        QCOMPARE(post("/api/konto/zaloguj", dobre).kod, 403);
        const QString kod = m_poczta->kod();   // nowy link z ostatniej wiadomości
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", kod}, {"nowe", "cudze haslo 1"}}).kod, 400);   // to link do czego innego
        QCOMPARE(post("/api/konto/potwierdz", {{"kod", "zgaduje"}}).kod, 400);
        QCOMPARE(post("/api/konto/potwierdz", {{"kod", kod}}).kod, 200);
        QCOMPARE(post("/api/konto/potwierdz", {{"kod", kod}}).kod, 400);   // jednorazowy
        QByteArray sesja = post("/api/konto/zaloguj", dobre).sesja();
        QVERIFY(!sesja.isEmpty());

        // Strona nie zdradza, kto ma konto
        QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).json()["wyslano"].toString(), QString("anna@example.com"));
        QVERIFY(m_poczta->tresci.last().contains("Masz już konto"));
        const qsizetype ile = m_poczta->tresci.size();
        QCOMPARE(post("/api/konto/przypomnij", {{"email", "nikt@example.com"}}).kod, 200);
        QCOMPARE(post("/api/konto/przypomnij", {{"email", "anna@example.com"}}).kod, 200);
        QTRY_COMPARE(m_poczta->tresci.size(), ile + 1);

        // Zwykła zmiana hasła unieważnia wysłany wcześniej link
        const QString stary = m_poczta->kod();
        sesja = post("/api/konto/zmien-haslo", {{"haslo", "dobre haslo"}, {"nowe", "inne haslo 1"}}, sesja).sesja();
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", stary}, {"nowe", "nowe haslo 1"}}).kod, 400);
        QCOMPARE(post("/api/konto/przypomnij", {{"email", "anna@example.com"}}).kod, 200);
        QTRY_COMPARE(m_poczta->tresci.size(), ile + 2);

        QVERIFY(get("/api/konto", "Cookie: " + sesja + "\r\n").json()["konto"].isObject());
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", m_poczta->kod()}, {"nowe", "krotkie"}}).kod, 400);
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", m_poczta->kod()}, {"nowe", "nowe haslo 1"}}).kod, 200);
        QVERIFY(get("/api/konto", "Cookie: " + sesja + "\r\n").json()["konto"].isNull());
        QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "inne haslo 1"}}).kod, 403);
        QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "nowe haslo 1"}}).kod, 200);
    }

    // ------------------------------------------------------------------ rezerwacje

    void rezerwacja()
    {
        const QJsonArray komplet{rzecz("narty", "170"), rzecz("kask", "M")};
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet)).kod, 401);
        const QByteArray anna = post("/api/konto/zaloz", noweKonto("anna@example.com")).sesja();
        const QByteArray ola = post("/api/konto/zaloz", noweKonto("ola@example.com")).sesja();

        const Wynik zarezerwowane = post("/api/rezerwacje", koszyk(komplet, 2, 3), anna);
        QCOMPARE(zarezerwowane.kod, 200);
        const QString id = zarezerwowane.json()["id"].toString();
        const QJsonValue zapisana = wiersz("rezerwacje");
        QCOMPARE(zapisana["konto"], wiersz("konta")["id"]);
        QCOMPARE(zapisana["data_do"].toString(), dzien(5));
        QCOMPARE(zapisana["pozycje"][1]["rozmiar"].toString(), QString("M"));
        QVERIFY(zapisana["cena"].toDouble() > 0 && !zapisana["taryfa"].toString().isEmpty());
        QVERIFY(m_poczta->tresci.last().contains(id) && m_poczta->tresci.last().contains("- Narty 170 cm"));
        QCOMPARE(wolne("kask", "M", 2, 1), 0);

        // Godzina odbioru jest nieobowiązkowa, ale musi być w godzinach otwarcia
        QVERIFY(zapisana["godzina"].isUndefined());
        QJsonObject zGodzina = koszyk({rzecz("narty", "170")}, 20);
        zGodzina["godzina"] = "21:00";
        QVERIFY(post("/api/rezerwacje", zGodzina, ola).blad().contains("O tej godzinie"));
        zGodzina["godzina"] = "10:00";
        const QString idPorannej = post("/api/rezerwacje", zGodzina, ola).json()["id"].toString();
        QCOMPARE(m_udawana->tabele["rezerwacje"].last()["godzina"].toString(), QString("10:00"));
        QVERIFY(m_poczta->tresci.last().contains("około 10:00"));
        QCOMPARE(post("/api/rezerwacje/anuluj", {{"id", idPorannej}}, ola).kod, 200);

        // Bez listy rezerwacji wyglądałoby, że kask jest wolny – wtedy strona nie przyjmuje nowych
        m_udawana->zepsuta = "rezerwacje";
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet, 2, 3), ola).kod, 503);
        const QJsonObject wAwarii = get("/api/stany").json();
        QVERIFY(!wAwarii["aktualne"].toBool() && wAwarii["konta"].toBool());
        m_udawana->zepsuta.clear();

        // Zajęty kask, nieznany oddział, oddział bez sprzętu
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet, 5, 1), ola).blad(), QString("W tym terminie nie ma: Kask M."));
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet, 6, 1, "NIGDZIE"), ola).kod, 409);
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet, 6, 1, "KARPACZ"), ola).kod, 409);

        // Cudzej nie da się anulować, a swoją tylko raz
        QCOMPARE(post("/api/rezerwacje/anuluj", {{"id", id}}, ola).kod, 404);
        QCOMPARE(post("/api/rezerwacje/anuluj", {{"id", id}}, anna).kod, 200);
        QCOMPARE(post("/api/rezerwacje/anuluj", {{"id", id}}, anna).kod, 404);
        QCOMPARE(wiersz("rezerwacje")["status"].toString(), QString("anulowana"));
        QCOMPARE(post("/api/rezerwacje", koszyk(komplet, 5, 1), ola).kod, 200);

        // Najwyżej tyle czynnych, ile mówi regulamin
        const QJsonArray narty{rzecz("narty", "170")};
        for (int i = 1; i < Stany::MAKS_REZERWACJI; ++i) QCOMPARE(post("/api/rezerwacje", koszyk(narty, 10 * i), ola).kod, 200);
        QVERIFY(post("/api/rezerwacje", koszyk(narty, 40), ola).blad().contains("Masz już"));

        // Jedna osoba nie zatka kolejki
        int kod = 0;
        for (int i = 0; i < 30 && kod != 429; ++i) kod = post("/api/rezerwacje", koszyk(narty, 40), ola).kod;
        QCOMPARE(kod, 429);
    }

    // Dwie osoby naraz po ostatnią sztukę – dostaje ją jedna
    void jednoczesnie()
    {
        const QByteArray sesja = post("/api/konto/zaloz", noweKonto("anna@example.com")).sesja();
        const QByteArray zapytanie = zapytaniePost("/api/rezerwacje", koszyk({rzecz("kask", "M")}), sesja);
        QTcpSocket pierwsza, druga;
        for (QTcpSocket* s : {&pierwsza, &druga}) {
            s->connectToHost(QHostAddress::LocalHost, m_serwer->port());
            s->write(zapytanie);
        }
        for (QTcpSocket* s : {&pierwsza, &druga}) QTRY_COMPARE_WITH_TIMEOUT(s->state(), QAbstractSocket::UnconnectedState, 10000);
        QCOMPARE(QByteArrayList({pierwsza.readAll().mid(9, 3), druga.readAll().mid(9, 3)}).count("200"), 1);
        QCOMPARE(m_udawana->tabele["rezerwacje"].size(), 1);
    }

    void godzinyOtwarcia()
    {
        zapisz("oddzialy.txt", "ZAKOPANE;;;;pn-pt 8:00-18:00\n");
        int sobota = 1;
        while (Stany::dzis().addDays(sobota).dayOfWeek() != 6) ++sobota;
        const QJsonArray narty{rzecz("narty", "170")};
        QVERIFY(post("/api/wycena", koszyk(narty, sobota, 2)).json()["przeszkoda"].toString().contains("W dniu odbioru"));
        QVERIFY(post("/api/wycena", koszyk(narty, sobota + 6, 1)).json()["przeszkoda"].toString().contains("W dniu zwrotu"));
        QCOMPARE(post("/api/wycena", koszyk(narty, sobota + 2, 1)).json()["przeszkoda"].toString(), QString());

        // Święto w poniedziałek: ani odbioru, ani zwrotu
        const int swieto = sobota + 9;
        const QDate dzien = Stany::dzis().addDays(swieto);
        zapisz("oddzialy.txt", "ZAKOPANE;;;;pn-pt 8:00-18:00, " + dzien.toString("d.MM").toUtf8() + " zamkniete\n");
        QVERIFY(post("/api/wycena", koszyk(narty, swieto, 1)).json()["przeszkoda"].toString().contains("W dniu odbioru"));
        QVERIFY(post("/api/wycena", koszyk(narty, swieto - 3, 3)).json()["przeszkoda"].toString().contains("W dniu zwrotu"));
        const QJsonValue zakopane = get("/api/stany").json()["oddzialy"][1];
        QVERIFY(zakopane["swieta"].toObject().contains(dzien.toString("MM-dd")) && zakopane["godziny"][0].isArray());
    }

    // ------------------------------------------------------------------ poczta, mapa, bezpieczeństwo

    void poczta()
    {
        QTcpServer serwer;
        QVERIFY(serwer.listen(QHostAddress::LocalHost));
        QByteArray rozmowa;
        connect(&serwer, &QTcpServer::newConnection, &serwer, [&] {
            QTcpSocket* s = serwer.nextPendingConnection();
            s->write("220 poczta\r\n");
            connect(s, &QTcpSocket::readyRead, s, [&rozmowa, s, list = false]() mutable {
                while (s->canReadLine()) {
                    const QByteArray linia = s->readLine();
                    rozmowa += linia;
                    if (list && linia != ".\r\n") continue;
                    s->write(linia.startsWith("EHLO") ? "250-poczta\r\n250 AUTH PLAIN\r\n" : linia.startsWith("AUTH") ? "235 ok\r\n"
                             : linia.startsWith("DATA") ? "354 dawaj\r\n" : linia.startsWith("QUIT") ? "221 pa\r\n" : "250 ok\r\n");
                    list = linia.startsWith("DATA");
                    if (linia.startsWith("QUIT")) s->disconnectFromHost();
                }
            });
        });
        PocztaSmtp poczta("127.0.0.1", serwer.serverPort(), "sklep@example.com", "haslo", "sklep@example.com", "Wypożyczalnia");
        poczta.wyslij("anna@example.com", "Zażółć\r\nBcc: ktos@example.com", "Cześć!\n");
        QTRY_VERIFY(rozmowa.contains("QUIT"));
        QVERIFY(rozmowa.contains("AUTH PLAIN " + QByteArray("\0sklep@example.com\0haslo", 24).toBase64()));
        QVERIFY(rozmowa.contains("MAIL FROM:<sklep@example.com>\r\nRCPT TO:<anna@example.com>\r\nDATA\r\n"));
        QVERIFY(rozmowa.contains("\r\n\r\n" + QByteArray("Cześć!\n").toBase64() + "\r\n.\r\n"));
        QVERIFY(!rozmowa.contains("Bcc"));

        // Wersja pokazowa: wiadomości w pliku
        PocztaPlik plik(m_folder->filePath("poczta.txt"));
        plik.wyslij("anna@example.com", "Temat", "Treść");
        QFile zapisane(m_folder->filePath("poczta.txt"));
        QVERIFY(zapisane.open(QIODevice::ReadOnly) && zapisane.readAll().contains("do: anna@example.com · Temat\n\nTreść"));
    }

    void mapa()
    {
        QVERIFY(Mapa::wPolsce(10, 568, 350));     // Zakopane
        QVERIFY(!Mapa::wPolsce(10, 301, 385));    // Nowy Jork
        QVERIFY(!Mapa::wPolsce(3, 4, 2));         // za daleko
        QCOMPARE(get("/mapa/10/301/385.png").kod, 404);
        QCOMPARE(get("/mapa/10/568/../../x.png").kod, 404);
    }

    void zleZapytania()
    {
        QCOMPARE(get("/../secrets.txt").kod, 404);
        QCOMPARE(get("/api/nie-ma").kod, 404);
        QCOMPARE(zapytaj("PUT / HTTP/1.1\r\n\r\n").kod, 405);
        QCOMPARE(zapytaj("bzdura\r\n\r\n").kod, 400);
        QCOMPARE(zapytaj("GET / HTTP/1.1\r\nX: " + QByteArray(9000, 'a')).kod, 431);
        QCOMPARE(zapytaj("POST /api/wycena HTTP/1.1\r\nContent-Type: application/json\r\nContent-Length: 99999\r\n\r\n").kod, 413);
        const Wynik head = zapytaj("HEAD / HTTP/1.1\r\n\r\n");
        QVERIFY(head.kod == 200 && head.tresc.isEmpty());

        // Obca strona nie wyśle nic w imieniu zalogowanego klienta
        const QByteArray obca = zapytaniePost("/api/konto/wyloguj", {}, "").replace("Origin: http://localhost", "Origin: http://zla.example");
        QCOMPARE(zapytaj(obca).kod, 403);
        QCOMPARE(zapytaj("POST /api/konto/wyloguj HTTP/1.1\r\nHost: localhost\r\nContent-Type: text/plain\r\n\r\n").kod, 403);

        // Bez https konta działają tylko na komputerze z serwerem – hasło nie idzie siecią otwartym tekstem
        const QByteArray zSieci = zapytaniePost("/api/konto/zaloz", noweKonto("anna@example.com"), "")
                                      .replace("Host: localhost", "Host: 192.168.1.5").replace("http://localhost", "http://192.168.1.5");
        QCOMPARE(zapytaj(zSieci).kod, 403);
        QVERIFY(m_udawana->zapytania.isEmpty());

        // Strona z adresem https: konta tylko dla zapytań, które przeszły przez program od szyfrowania
        m_serwer = std::make_unique<SerwerWww>("https://192.168.1.5");
        m_serwer->dodaj(*m_konta);
        QVERIFY(m_serwer->uruchom(QHostAddress(QHostAddress::LocalHost), 0));
        QCOMPARE(zapytaj(zSieci).kod, 403);
        const Wynik szyfrowane = zapytaj(QByteArray(zSieci).replace("Origin: http:", "X-Forwarded-Proto: https\r\nOrigin: https:"));
        QCOMPARE(szyfrowane.kod, 200);
        QVERIFY(szyfrowane.naglowki.contains("Strict-Transport-Security"));

        // Inna nazwa w zapytaniu albo brak skrzynki pocztowej: kont nie ma
        const QByteArray zeStrony = QByteArray(zSieci).replace("Origin: http:", "X-Forwarded-Proto: https\r\nOrigin: https:")
                                        .replace("anna@", "ewka@");
        QCOMPARE(zapytaj(QByteArray(zeStrony).replace("192.168.1.5", "zla.example")).kod, 403);
        m_serwer->wylaczKonta();
        QCOMPARE(zapytaj(zeStrony).kod, 403);
    }

    // Bez zaufanego programu od https dopisane nagłówki nic nie dają
    void podrobioneNaglowki()
    {
        QCOMPARE(zapytaj(zapytaniePost("/api/konto/zaloz", noweKonto("anna@example.com"), "")
                             .replace("Host: localhost", "Host: strona.example\r\nX-Forwarded-Proto: https")
                             .replace("Origin: http://localhost", "Origin: https://strona.example")).kod, 403);
        QVERIFY(m_udawana->zapytania.isEmpty());
    }

    void limitZapytan()
    {
        m_serwer = std::make_unique<SerwerWww>("https://strona.example");
        m_serwer->dodaj(*m_strony);
        QVERIFY(m_serwer->uruchom(QHostAddress(QHostAddress::LocalHost), 0));
        const auto od = [&](const QByteArray& adres) {
            return zapytaj("HEAD /styl.css HTTP/1.1\r\nHost: strona.example\r\nX-Forwarded-Proto: https\r\nX-Forwarded-For: " + adres + "\r\n\r\n").kod;
        };
        // Klient może dopisać sobie początek nagłówka; liczy się koniec, który dodaje program od https
        for (int i = 0; i < SerwerWww::ZAPYTAN_NA_MINUTE; ++i) QCOMPARE(od("10.0.0." + QByteArray::number(i % 200) + ", 203.0.113.7"), 200);
        QCOMPARE(od("203.0.113.7"), 429);
        QCOMPARE(od("::ffff:203.0.113.7"), 429);
        QCOMPARE(od("203.0.113.8"), 200);
        for (int i = 0; i < SerwerWww::ZAPYTAN_NA_MINUTE; ++i) QCOMPARE(od("2001:db8:1:2::" + QByteArray::number(i)), 200);
        QCOMPARE(od("2001:db8:1:2:ffff::1"), 429);   // ta sama sieć domowa
        QCOMPARE(od("2001:db8:1:3::1"), 200);
        QCOMPARE(get("/").kod, 200);   // ten komputer
    }

    void limitPolaczen()
    {
        std::vector<std::unique_ptr<QTcpSocket>> trzymane;
        m_serwer->ustawLimitPolaczen(20);
        for (int i = 0; i < 20; ++i) {
            trzymane.push_back(std::make_unique<QTcpSocket>());
            trzymane.back()->connectToHost(QHostAddress::LocalHost, m_serwer->port());
            QVERIFY(trzymane.back()->waitForConnected(2000));
            QCoreApplication::processEvents();
        }
        QCOMPARE(get("/").kod, 0);
        trzymane.clear();
        QTRY_COMPARE(get("/").kod, 200);
    }

    // Próby wyciągnięcia cudzych danych: przez cudzą rezerwację, dopisane pola, podrobione filtry i sesje
    void cudzeDane()
    {
        const QByteArray anna = post("/api/konto/zaloz", noweKonto("anna@example.com")).sesja();
        QJsonObject zly = noweKonto("zly@example.com");
        zly["imie"] = "Zenon";
        zly["nazwisko"] = "Podgladacz";
        zly["telefon"] = "700 100 200";
        zly["id"] = "wybrany-numer";          // pola, których formularz nie ma
        zly["regulamin"] = "podmieniony";
        const QByteArray obcy = post("/api/konto/zaloz", zly).sesja();
        QVERIFY(!anna.isEmpty() && !obcy.isEmpty());
        const QString idAnny = wiersz("konta")["id"].toString();
        QVERIFY(m_udawana->tabele["konta"].last()["id"].toString() != "wybrany-numer");
        QCOMPARE(m_udawana->tabele["konta"].last()["regulamin"].toString(), QString("2026-12-01"));

        QCOMPARE(post("/api/rezerwacje", koszyk({rzecz("narty", "170")}), anna).kod, 200);
        const QString rezerwacja = wiersz("rezerwacje")["id"].toString();

        // Cudzej rezerwacji nie da się anulować ani obejść filtra dopisanym warunkiem
        for (const QString& id : {rezerwacja, rezerwacja + "&konto=eq." + idAnny, rezerwacja + "%26konto=eq." + idAnny,
                                  QString("*"), QString(), QString("x&or=(status.eq.nowa)"), rezerwacja + "#", "../konta?id=eq." + idAnny}) {
            QVERIFY2(post("/api/rezerwacje/anuluj", {{"id", id}}, obcy).kod != 200, qPrintable(id));
        }
        QCOMPARE(wiersz("rezerwacje")["status"].toString(), QString("nowa"));
        QCOMPARE(wiersz("konta")["imie"].toString(), QString("Anna"));

        // Rezerwacja i zmiana danych „w imieniu” Anny: liczy się sesja, nie to, co przyszło w treści
        QJsonObject podrobiona = koszyk({rzecz("kask", "M")});
        podrobiona["konto"] = idAnny;
        podrobiona["cena"] = 0;
        QCOMPARE(post("/api/rezerwacje", podrobiona, obcy).kod, 200);
        QVERIFY(m_udawana->tabele["rezerwacje"].last()["konto"].toString() != idAnny);
        QVERIFY(m_udawana->tabele["rezerwacje"].last()["cena"].toDouble() > 0);
        QCOMPARE(post("/api/konto/zmien", {{"imie", "Zenon"}, {"nazwisko", "Podgladacz"}, {"telefon", "700100200"}, {"id", idAnny},
                                           {"email", "anna@example.com"}, {"haslo", "x"}, {"potwierdzone", true}}, obcy).kod, 200);
        QCOMPARE(wiersz("konta")["nazwisko"].toString(), QString("Kowalska"));
        QCOMPARE(m_udawana->tabele["konta"].last()["email"].toString(), QString("zly@example.com"));

        // Każdy widzi tylko swoje konto
        const QByteArray widziObcy = get("/api/konto?id=eq." + idAnny.toLatin1(), "Cookie: " + obcy + "\r\n").tresc
                                     + get("/api/konto/moje-dane", "Cookie: " + obcy + "\r\n").tresc;
        QVERIFY(widziObcy.contains("Podgladacz") && !widziObcy.contains("Kowalska") && !widziObcy.contains("anna@"));

        // Bez logowania i z wymyśloną sesją nie widać nikogo
        const QList<QByteArray> sesje{"", "Cookie: sesja=\r\n", "Cookie: sesja=" + idAnny.toLatin1() + "\r\n", "Cookie: sesja=*\r\n",
                                      "Cookie: " + anna.chopped(1) + "\r\n", "Cookie: " + anna.toLower() + "\r\n"};
        for (const QByteArray& sesja : sesje) {
            for (const char* adres : {"/api/konto", "/api/konto/moje-dane", "/api/stany", "/api/rezerwacje", "/konto", "/rezerwacja"}) {
                const QByteArray tresc = get(adres, sesja).tresc;
                for (const char* dana : {"Kowalska", "anna@example.com", "600 100 200", "Podgladacz", "220000$"}) QVERIFY2(!tresc.contains(dana), adres);
                QVERIFY2(!tresc.contains(idAnny.toLatin1()), adres);
            }
        }
        QCOMPARE(m_konta->zalogowany({}).idKonta, QString());

        // Błąd bazy nie pokazuje klientowi żadnych szczegółów, a danych nikt nie zapamiętuje po drodze
        QVERIFY(get("/api/konto", "Cookie: " + anna + "\r\n").naglowki.contains("Cache-Control: no-store"));
        m_udawana->blad = true;
        const QByteArray awaria = get("/api/konto", "Cookie: " + anna + "\r\n").tresc;
        QVERIFY(!awaria.contains("sb_secret") && !awaria.contains("127.0.0.1") && !awaria.contains("select"));
    }

    // Nikt nie zasypie kogoś wiadomościami, a zablokowany właściciel wraca przez link
    void limityWiadomosci()
    {
        m_poczta->dziala = true;
        const QJsonObject adres{{"email", "anna@example.com"}};
        for (int i = 0; i < 3; ++i) QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).kod, 200);
        QCOMPARE(post("/api/konto/zaloz", noweKonto("anna@example.com")).kod, 429);
        QCOMPARE(m_poczta->tresci.size(), 3);
        // Dobre hasło do niepotwierdzonego konta też nie wyśle czwartej
        QVERIFY(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "dobre haslo"}}).blad().contains("kilka wiadomości"));
        QCOMPARE(m_poczta->tresci.size(), 3);

        for (int i = 0; i < 3; ++i) QCOMPARE(post("/api/konto/przypomnij", adres).kod, 200);
        QTRY_COMPARE(m_poczta->tresci.size(), 6);
        // Odmowa jest taka sama dla adresu bez konta
        const Wynik zaDuzo = post("/api/konto/przypomnij", adres);
        QCOMPARE(zaDuzo.kod, 429);
        for (int i = 0; i < 3; ++i) QCOMPARE(post("/api/konto/przypomnij", {{"email", "nikt@example.com"}}).kod, 200);
        QCOMPARE(post("/api/konto/przypomnij", {{"email", "nikt@example.com"}}).tresc, zaDuzo.tresc);
        QCOMPARE(m_poczta->tresci.size(), 6);

        // Obcy zablokował konto złymi hasłami; nowe hasło z linku zdejmuje blokadę od razu
        while (m_konta->blokada().proba("anna@example.com") == 0) {}
        const QJsonObject nowe{{"email", "anna@example.com"}, {"haslo", "kot lubi deszcz"}};
        QCOMPARE(post("/api/konto/zaloguj", nowe).kod, 429);
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", m_poczta->kod()}, {"nowe", "kot lubi deszcz"}}).kod, 200);
        QCOMPARE(post("/api/konto/zaloguj", nowe).kod, 200);
        QCOMPARE(post("/api/konto/przypomnij", adres).kod, 200);   // limit też od nowa

        // Jeden komputer nie obdzieli wiadomościami wielu osób
        int wyslane = 0;
        for (int i = 0; i < 20; ++i) wyslane += post("/api/konto/przypomnij", {{"email", QString("ktos%1@example.com").arg(i)}}).kod == 200 ? 1 : 0;
        QVERIFY2(wyslane < 15, qPrintable(QString::number(wyslane)));
    }

    void kluczDostepu()
    {
#ifndef Z_OPENSSL
        QCOMPARE(post("/api/passkey/wyzwanie", {}).kod, 403);
        QSKIP("Bez OpenSSL nie ma logowania kluczem dostępu");
#else
        const auto wyzwanie = [this] { return post("/api/passkey/wyzwanie", {}).json()["wyzwanie"].toString(); };
        const QByteArray sesja = post("/api/konto/zaloz", noweKonto("anna@example.com")).sesja();
        const QByteArray obcy = post("/api/konto/zaloz", noweKonto("zly@example.com")).sesja();
        QCOMPARE(get("/api/passkey").json()["dostepne"].toBool(), false);   // jeszcze nie wiadomo, czy baza ma tabelę
        QCOMPARE(post("/api/passkey/wyzwanie", {}).kod, 403);
        m_passkey->sprawdzBaze();
        QTRY_VERIFY(get("/api/passkey").json()["dostepne"].toBool());

        // Dodawanie: zalogowany i z hasłem
        Telefon telefon;
        QCOMPARE(post("/api/passkey/dodaj", {{"haslo", "dobre haslo"}}).kod, 401);
        QCOMPARE(post("/api/passkey/dodaj", {{"haslo", "zle haslo"}}, sesja).kod, 403);
        const auto dodaj = [&](const QByteArray& kto) { return post("/api/passkey/dodaj", {{"haslo", "dobre haslo"}}, kto).json()["wyzwanie"].toString(); };
        QCOMPARE(post("/api/passkey/zapisz", telefon.nowy(dodaj(sesja)), obcy).kod, 400);    // cudze wyzwanie
        QCOMPARE(post("/api/passkey/zapisz", telefon.nowy(wyzwanie()), sesja).kod, 400);     // wyzwanie do logowania
        QCOMPARE(post("/api/passkey/zapisz", telefon.nowy("wymyslone"), sesja).kod, 400);
        QJsonObject slaby = telefon.nowy(dodaj(sesja));
        slaby["klucz"] = "AAAA";
        QCOMPARE(post("/api/passkey/zapisz", slaby, sesja).kod, 400);
        QCOMPARE(post("/api/passkey/zapisz", telefon.nowy(dodaj(sesja)), sesja).kod, 200);
        QVERIFY(m_poczta->tresci.last().contains("Nowy klucz dostępu"));
        QCOMPARE(get("/api/passkey", "Cookie: " + sesja + "\r\n").json()["klucze"].toArray().size(), 1);
        QCOMPARE(get("/api/passkey", "Cookie: " + obcy + "\r\n").json()["klucze"].toArray().size(), 0);

        // Logowanie; ten sam podpis drugi raz już nie działa
        const auto czyje = [this](const Wynik& w) {
            return QJsonValue(get("/api/konto", "Cookie: " + w.sesja() + "\r\n").json())["konto"]["email"].toString();
        };
        const QJsonObject dobre = telefon.logowanie(wyzwanie());
        const Wynik zalogowany = post("/api/passkey/zaloguj", dobre);
        QCOMPARE(zalogowany.kod, 200);
        QCOMPARE(czyje(zalogowany), QString("anna@example.com"));
        QCOMPARE(post("/api/passkey/zaloguj", dobre).kod, 403);

        // Działa także podczas blokady po złych hasłach
        while (m_konta->blokada().proba("anna@example.com") == 0) {}
        QCOMPARE(post("/api/konto/zaloguj", {{"email", "anna@example.com"}, {"haslo", "dobre haslo"}}).kod, 429);
        QCOMPARE(post("/api/passkey/zaloguj", telefon.logowanie(wyzwanie())).kod, 200);

        // Podrobiona strona, inna domena, bez odcisku palca, cudzy klucz, zmieniony podpis
        const auto odrzucone = [&](const char* opis, const QJsonObject& dane) { QVERIFY2(post("/api/passkey/zaloguj", dane).kod == 403, opis); };
        telefon.strona = "https://localhost.zly.pl";
        odrzucone("podrobiona strona", telefon.logowanie(wyzwanie()));
        telefon.strona = "http://localhost";
        telefon.domena = "zly.pl";
        odrzucone("inna domena", telefon.logowanie(wyzwanie()));
        telefon.domena = "localhost";
        telefon.znaczniki = 0x01;
        odrzucone("bez odcisku palca", telefon.logowanie(wyzwanie()));
        telefon.znaczniki = 0x05;
        Telefon zlodzieja;   // zna numer klucza, ale nie ma klucza prywatnego
        odrzucone("cudzy klucz", zlodzieja.logowanie(wyzwanie()));
        QJsonObject zmieniony = telefon.logowanie(wyzwanie());
        zmieniony["urzadzenie"] = Telefon::tekst(telefon.urzadzenie(0x08));
        odrzucone("zmieniona treść", zmieniony);
        zmieniony = telefon.logowanie(wyzwanie());
        zmieniony["podpis"] = "";
        odrzucone("bez podpisu", zmieniony);
        odrzucone("wyzwanie do dodawania", telefon.logowanie(dodaj(sesja)));
        odrzucone("puste", {});

        // Kopia klucza: licznik się cofa
        telefon.licznik = 7;
        QCOMPARE(post("/api/passkey/zaloguj", telefon.logowanie(wyzwanie())).kod, 200);
        QTRY_COMPARE(wiersz("klucze_dostepu")["licznik"].toInt(), 7);
        odrzucone("kopia klucza", telefon.logowanie(wyzwanie()));

        // Usuwanie: tylko własnego; nowe hasło z linku usuwa wszystkie
        const QJsonObject numer{{"id", Telefon::tekst(telefon.id)}};
        QCOMPARE(post("/api/passkey/usun", numer).kod, 401);
        QCOMPARE(post("/api/passkey/usun", numer, obcy).kod, 404);
        QCOMPARE(post("/api/passkey/usun", numer, sesja).kod, 200);
        QVERIFY(m_udawana->tabele["klucze_dostepu"].isEmpty());
        m_konta->blokada().zdejmij("anna@example.com");
        QCOMPARE(post("/api/passkey/zapisz", telefon.nowy(dodaj(sesja)), sesja).kod, 200);
        const qsizetype ile = m_poczta->tresci.size();
        QCOMPARE(post("/api/konto/przypomnij", {{"email", "anna@example.com"}}).kod, 200);
        QTRY_COMPARE(m_poczta->tresci.size(), ile + 1);
        QCOMPARE(post("/api/konto/ustaw-haslo", {{"kod", m_poczta->kod()}, {"nowe", "kot lubi deszcz"}}).kod, 200);
        QTRY_VERIFY(m_udawana->tabele["klucze_dostepu"].isEmpty());
#endif
    }

    // Zgadywanie jednego hasła z wielu adresów, a przy tym strona odpowiada innym
    void zgadywanieHasla()
    {
        const QString konto = "anna@example.com";
        QVERIFY(m_konta->wolnoProbowac("próba", 1) && !m_konta->wolnoProbowac("próba", 1));

        // Po piątej złej próbie coraz dłuższe przerwy, a na końcu zawsze tydzień
        Blokada blokada;
        for (int i = 0; i < 4; ++i) QCOMPARE(blokada.proba(konto), 0);
        QCOMPARE(blokada.ileCzekac(konto), 0);
        for (const auto& [minut, opis] : QList<QPair<int, QString>>{{1, "minutę"}, {5, "5 minut"}, {10, "10 minut"}, {30, "30 minut"},
                                                                     {60, "godzinę"}, {120, "2 godziny"}, {7 * 24 * 60, "tydzień"}, {7 * 24 * 60, "tydzień"}}) {
            QCOMPARE(blokada.proba(konto), 0);
            const qint64 czekac = blokada.proba(konto);   // za wcześnie – ta próba się nie liczy
            QVERIFY2(czekac > minut * 60 - 5 && czekac <= minut * 60, qPrintable(opis));
            QCOMPARE(Blokada::opisCzasu(czekac), opis);
            QCOMPARE(blokada.proba("ktos@example.com"), 0);
            blokada.zdejmij("ktos@example.com");
            blokada.zapomnijStare();
            blokada.przesunCzas(minut * 60);
        }
        QCOMPARE(blokada.ileCzekac(konto), 0);
        blokada.zapomnijStare();   // po tygodniu spokoju znowu pięć prób
        for (int i = 0; i < 4; ++i) QCOMPARE(blokada.proba(konto), 0);
        QCOMPARE(blokada.ileCzekac(konto), 0);
        blokada.zdejmij(konto);

        // Awaria bazy nie liczy się jako złe hasło, a dwadzieścia prób naraz to dalej tylko pięć
        m_udawana->blad = true;
        for (int i = 0; i < 7; ++i) QCOMPARE(post("/api/konto/zaloguj", {{"email", konto}, {"haslo", "zle"}}).kod, 503);
        m_udawana->blad = false;
        QCOMPARE(m_konta->blokada().ileCzekac(konto), 0);
        QStringList kody;
        std::vector<std::unique_ptr<QTcpSocket>> naraz;
        for (int i = 0; i < 20; ++i) {
            naraz.push_back(std::make_unique<QTcpSocket>());
            QTcpSocket* s = naraz.back().get();
            connect(s, &QTcpSocket::disconnected, this, [s, &kody] { kody << s->readAll().mid(9, 3); });
            s->connectToHost(QHostAddress::LocalHost, m_serwer->port());
            s->write(zapytaniePost("/api/konto/zaloguj", {{"email", konto}, {"haslo", "zle"}}, ""));
        }
        QTRY_COMPARE_WITH_TIMEOUT(kody.size(), 20, 15000);
        QCOMPARE(kody.count("403"), 5);
        QCOMPARE(kody.count("429"), 15);
        const Wynik odmowa = post("/api/konto/zaloguj", {{"email", konto}, {"haslo", "dobre haslo"}});
        QVERIFY(odmowa.json()["czekaj"].toInt() > 50 && odmowa.blad().contains("Następna próba za minutę") && odmowa.blad().contains("nowe hasło"));
        m_udawana->zapytania.clear();

        // Kilka logowań naraz: w trakcie liczenia zwykła strona przychodzi pierwsza
        QStringList kolejnosc;
        std::vector<std::unique_ptr<QTcpSocket>> gniazda;
        const auto wyslij = [&](const QByteArray& zapytanie, const QString& nazwa) {
            gniazda.push_back(std::make_unique<QTcpSocket>());
            QTcpSocket* s = gniazda.back().get();
            connect(s, &QTcpSocket::disconnected, this, [&kolejnosc, nazwa] { kolejnosc << nazwa; });
            s->connectToHost(QHostAddress::LocalHost, m_serwer->port());
            s->write(zapytanie);
        };
        for (int i = 0; i < 12; ++i) {
            wyslij(zapytaniePost("/api/konto/zaloguj", {{"email", QString("nikt%1@example.com").arg(i)}, {"haslo", "zle haslo"}}, ""), "logowanie");
        }
        QTRY_COMPARE(m_udawana->bylo("GET konta").size(), 12);
        wyslij("GET /regulamin HTTP/1.1\r\nHost: localhost\r\n\r\n", "strona");
        QTRY_COMPARE_WITH_TIMEOUT(kolejnosc.size(), 13, 15000);
        QVERIFY2(kolejnosc.indexOf("strona") < 10, qPrintable(kolejnosc.join(' ')));
    }
};

QTEST_GUILESS_MAIN(TestWww)
#include "test_www.moc"
