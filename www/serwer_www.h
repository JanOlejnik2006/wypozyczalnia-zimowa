// Serwer strony WWW z dostępnością sprzętu – mały serwer HTTP na QTcpServer.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – SerwerWww::Odpowiedz;
//   - POLIMORFIZM      – pliki czyta przez Repozytorium&.
//
// Adresy (tylko GET i HEAD):
//   /                  strona (HTML)
//   /api/dostepnosc    {"pobrano":"…","aktualne":true,"oddzialy":[…],"sprzet":[…],"cennik":{…},"komplety":[…]}
//
// Oddziały i sprzęt pochodzą z Supabase (tabele oddzialy i sprzet – bez klientów i wypożyczeń) i są
// pamiętane przez chwilę, więc odświeżanie strony nie obciąża bazy. Klucz do bazy zna tylko ten program.
// Ceny, komplety, telefony, godziny otwarcia i miejsca na mapie – z plików aplikacji (Repozytorium);
// czytane przy każdym pobraniu z bazy, więc po zmianie pliku nie trzeba uruchamiać serwera od nowa.

#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QList>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <functional>
#include <vector>

#include "model/cennik.h"
#include "model/oddzial.h"

class QNetworkAccessManager;
class QTcpServer;
class QTcpSocket;
class Repozytorium;

class SerwerWww : public QObject {
    Q_OBJECT

public:
    struct Odpowiedz {
        int kod = 200;
        QByteArray typ = "application/json; charset=utf-8";
        QByteArray tresc;
    };

    SerwerWww(const QString& adresBazy, const QString& klucz, const QByteArray& strona, Repozytorium& pliki,
              QObject* rodzic = nullptr);

    // Cennik, komplety i oddziały z plików; przy błędzie zostają poprzednie
    bool wczytajPliki(QString* blad = nullptr);

    bool uruchom(const QHostAddress& adres, quint16 port, QString* blad = nullptr);
    quint16 port() const;
    void ustawWaznosc(int ms);   // jak długo pamiętać dane z bazy (domyślnie 15 s)

private:
    void odbierz(QTcpSocket* polaczenie);
    void obsluz(QTcpSocket* polaczenie, const QByteArray& metoda, const QByteArray& sciezka);
    static void wyslij(QTcpSocket* polaczenie, const Odpowiedz& odpowiedz, bool zTrescia = true);

    void podajDostepnosc(QTcpSocket* polaczenie, bool zTrescia);
    void pobierzZBazy();
    // Wolne sztuki: {oddział, rodzaj, rozmiar} → ile; 0 = są, ale wszystkie zajęte
    using Wolne = QMap<QStringList, int>;
    void pobierzSprzet(const QJsonArray& oddzialy, const Wolne& dotad, int odWiersza);
    void zakonczPobieranie(bool ok);
    Odpowiedz dostepnosc() const;
    QJsonArray opisOddzialow() const;
    using WynikPobrania = std::function<void(bool ok, const QJsonArray& wiersze)>;
    void pobierz(const QString& zapytanie, const WynikPobrania& wynik);

    struct Czekajacy {
        QPointer<QTcpSocket> polaczenie;
        bool zTrescia = true;
    };

    QString m_adresBazy;
    QString m_klucz;
    QByteArray m_strona;
    Repozytorium& m_pliki;
    QTcpServer* m_serwer = nullptr;
    QNetworkAccessManager* m_siec = nullptr;
    QHash<QTcpSocket*, QByteArray> m_naglowki;   // to, co już przyszło od przeglądarki

    Cennik m_cennik;
    std::vector<Oddzial> m_informacje;   // telefony, położenie i godziny z pliku
    QJsonArray m_oddzialy;               // z bazy: id, nazwa, adres
    Wolne m_wolne;
    QDateTime m_pobrano;          // nieustawione = jeszcze nic nie pobrano
    bool m_aktualne = false;      // false = ostatnie pobranie się nie udało, dane są starsze
    bool m_pobieranie = false;
    int m_waznoscMs = 15000;
    QList<Czekajacy> m_czekajacy;
};
