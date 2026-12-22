// Serwer strony WWW z dostępnością sprzętu – mały serwer HTTP na QTcpServer.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – SerwerWww::Odpowiedz.
//
// Adresy (tylko GET i HEAD):
//   /                  strona (HTML)
//   /api/dostepnosc    {"pobrano":"…","aktualne":true,"oddzialy":[…],"dostepnosc":[…]}
//
// Dane pochodzą z Supabase (tabela oddzialy i widok dostepnosc – bez klientów i wypożyczeń) i są
// pamiętane przez chwilę, więc odświeżanie strony nie obciąża bazy. Klucz do bazy zna tylko ten program.

#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <functional>

class QNetworkAccessManager;
class QTcpServer;
class QTcpSocket;

class SerwerWww : public QObject {
    Q_OBJECT

public:
    struct Odpowiedz {
        int kod = 200;
        QByteArray typ = "application/json; charset=utf-8";
        QByteArray tresc;
    };

    SerwerWww(const QString& adresBazy, const QString& klucz, const QByteArray& strona, QObject* rodzic = nullptr);

    bool uruchom(const QHostAddress& adres, quint16 port, QString* blad = nullptr);
    quint16 port() const;
    void ustawWaznosc(int ms);   // jak długo pamiętać dane z bazy (domyślnie 15 s)

private:
    void odbierz(QTcpSocket* polaczenie);
    void obsluz(QTcpSocket* polaczenie, const QByteArray& metoda, const QByteArray& sciezka);
    static void wyslij(QTcpSocket* polaczenie, const Odpowiedz& odpowiedz, bool zTrescia = true);

    void podajDostepnosc(QTcpSocket* polaczenie, bool zTrescia);
    void pobierzZBazy();
    void zakonczPobieranie(bool ok);
    Odpowiedz dostepnosc() const;
    using WynikPobrania = std::function<void(bool ok, const QJsonArray& wiersze)>;
    void pobierz(const QString& zapytanie, const WynikPobrania& wynik);

    struct Czekajacy {
        QPointer<QTcpSocket> polaczenie;
        bool zTrescia = true;
    };

    QString m_adresBazy;
    QString m_klucz;
    QByteArray m_strona;
    QTcpServer* m_serwer = nullptr;
    QNetworkAccessManager* m_siec = nullptr;
    QHash<QTcpSocket*, QByteArray> m_naglowki;   // to, co już przyszło od przeglądarki

    QJsonArray m_oddzialy;
    QJsonArray m_dostepnosc;
    QDateTime m_pobrano;          // nieustawione = jeszcze nic nie pobrano
    bool m_aktualne = false;      // false = ostatnie pobranie się nie udało, dane są starsze
    bool m_pobieranie = false;
    int m_waznoscMs = 15000;
    QList<Czekajacy> m_czekajacy;
};
