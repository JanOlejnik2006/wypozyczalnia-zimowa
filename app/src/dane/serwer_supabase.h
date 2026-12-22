// Serwer Supabase – wysyłanie operacji z KolejkaSync przez REST API (PostgREST), gdy jest internet.
//
// Wymagania prowadzącego: – (dodatek po MVP; korzysta z KolejkaSync i jej klasy wewnętrznej Operacja)
//
// Jak działa:
//   - co 30 s (i od razu po dopisaniu operacji) wysyła najstarszą operację z kolejki;
//   - jedna operacja = kilka zapytań po kolei: oddziały (gdy brak), sprzęt, wypożyczenie, pozycje
//     – wiersze nadpisywane (upsert), na końcu wpis w tabeli operacje (powtórka ignorowana);
//   - niezwrócone pozycje i otwarte wypożyczenie idą bez kolumn zwrotu i statusu: operacja, która długo
//     czekała w kolejce, nie cofnie zwrotu przyjętego w międzyczasie przez inny oddział;
//   - dopiero gdy wszystkie się udadzą, operacja znika z kolejki – zerwane połączenie niczego nie gubi;
//   - pusta kolejka: tylko lekkie zapytanie, żeby wiedzieć, czy serwer jest osiągalny (online/offline).
//
// Adres z config.txt (serwer_url), klucz z secrets.txt (supabase_klucz) – klucz nigdy w repo.

#pragma once

#include <QJsonArray>
#include <QObject>
#include <QString>
#include <vector>

#include "dane/kolejka_sync.h"

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

class SerwerSupabase : public QObject {
    Q_OBJECT

public:
    enum class Stan {
        Laczenie,   // jeszcze nie wiadomo
        Online,
        Offline,    // brak połączenia – operacje czekają w kolejce
        Blad,       // serwer odrzucił operację – czeka w kolejce, opis w opisStanu()
    };

    // Jedno zapytanie REST: POST adres/rest/v1/<tabela> z nagłówkiem Prefer
    struct Zapytanie {
        QString tabela;
        QJsonArray wiersze;
        bool nadpisz = true;   // true = upsert (merge-duplicates), false = pomiń istniejące (ignore-duplicates)
    };

    SerwerSupabase(const QString& adres, const QString& klucz, KolejkaSync& kolejka, QObject* rodzic = nullptr);

    void uruchom();
    Stan stan() const;
    QString opisStanu() const;   // np. "online", "offline", "błąd: …"

    // Zapytania potrzebne do wysłania jednej operacji (publiczne dla testów)
    static std::vector<Zapytanie> zapytania(const KolejkaSync::Operacja& operacja, const QString& oddzial);

signals:
    void stanZmieniony();
    void zsynchronizowano();   // kolejka pusta i serwer odpowiada – można pobierać zmiany innych oddziałów

private:
    void wyslijNastepna();
    void wyslijZapytanie();
    void sprawdzPolaczenie();
    void ustawStan(Stan stan, const QString& opis = {});
    // false = błąd sieci (offline) albo serwer odrzucił zapytanie (opis w m_opis)
    bool obsluzOdpowiedz(QNetworkReply* odpowiedz);

    QString m_adres;
    QString m_klucz;
    KolejkaSync& m_kolejka;
    QNetworkAccessManager* m_siec = nullptr;
    QTimer* m_timer = nullptr;

    bool m_zajety = false;
    std::vector<Zapytanie> m_doWyslania;   // zapytania bieżącej operacji
    Stan m_stan = Stan::Laczenie;
    QString m_opis = "łączenie…";
};
