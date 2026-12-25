// Kolejka synchronizacji – operacje oddziału czekające na wysłanie na serwer (tryb offline).
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – KolejkaSync::Operacja (jedna operacja czekająca na wysłanie);
//   - ZAPIS DO PLIKU i ODCZYT Z PLIKU – kolejka leży w dane/kolejka_sync.txt i przetrwa zamknięcie programu.
//
// Wypozyczalnia po każdej udanej zmianie dopisuje tu operację, a SerwerSupabase wysyła je po kolei
// (najstarsza pierwsza) i usuwa wysłane. Bez internetu operacje po prostu czekają w pliku.
//
// Operacja niesie gotowe wiersze tabel serwera (db/schema.sql) w polu dane, np.
//   {"sprzet":[{...}], "wypozyczenie":{...}, "pozycje":[{...}]}
//   zamowienie – wiersz tabeli zamowienia (sprzęt między oddziałami);
//   sprzet_powiazany, pozycje_wczesniejsze – wiersze, których operacja nie zmienia; serwer dopisuje je
//   tylko, gdy ich nie zna (inny oddział mógł je w międzyczasie zmienić)
// więc ponowne wysłanie tej samej operacji niczego nie psuje (serwer nadpisuje wiersze).
//
// Format pliku: jedna operacja w linii, id;typ;uid;czas;dane (dane = JSON w jednej linii, na końcu, zaszyfrowany).

#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <memory>
#include <optional>
#include <vector>

#include "dane/szyfr.h"

class Sprzet;
class Klient;
class Wypozyczenie;

class KolejkaSync : public QObject {
    Q_OBJECT

public:
    // Klasa wewnętrzna: jedna operacja czekająca na wysłanie
    struct Operacja {
        QString id;          // np. "ZAKOPANE-OP-1765290000123" – serwer ignoruje powtórki
        QString typ;         // wypozyczenie, zwrot, przedluzenie, nowy_sprzet, zmiana_stanu,
                             // zamowienie, wyslanie, dostawa
        QString uid;         // sprzęt, którego dotyczy (pusty, gdy kilku sztuk)
        QDateTime czas;      // czas operacji w oddziale (symulowana data z Zegar)
        QJsonObject dane;
    };

    KolejkaSync(const QString& plik, const QString& oddzial, QObject* rodzic = nullptr);

    void ustawSzyfr(const Szyfr& szyfr) { m_szyfr = szyfr; }   // przed wczytaj(); wiersze zawierają nazwiska i telefony

    // Brak pliku = pusta kolejka (true)
    bool wczytaj(QString* blad = nullptr);

    // Dopisuje operację i od razu zapisuje plik
    bool dodaj(const QString& typ, const QString& uid, const QDateTime& czas, const QJsonObject& dane,
               QString* blad = nullptr);

    // Usuwa najstarszą operację (po wysłaniu) i zapisuje plik
    bool usunPierwsza(QString* blad = nullptr);

    const std::vector<Operacja>& operacje() const;
    bool pusta() const;
    int rozmiar() const;
    QString oddzial() const;

    // Wiersze tabel serwera (nazwy kolumn jak w db/schema.sql)
    static QJsonObject wierszSprzetu(const Sprzet& sprzet);
    // idRezerwacji – z której rezerwacji ze strony WWW; serwer oznaczy ją jako odebraną
    static QJsonObject wierszWypozyczenia(const Wypozyczenie& wypozyczenie, const Klient* klient,
                                          const QString& idRezerwacji = {});
    static QJsonObject wierszPozycji(const Wypozyczenie& wypozyczenie, const QString& uid, const QString& oddzialZwrotu);
    // Odwrotnie: wiersz tabeli sprzet → obiekt właściwej klasy; nullptr = zły typ, cechy albo stan
    static std::unique_ptr<Sprzet> sprzetZWiersza(const QJsonObject& wiersz);
    // Cechy "dlugosc=170,din=8" → {"dlugosc":170,"din":8} (liczby jako liczby)
    static QJsonObject cechyJson(const QString& cechyTekst);

signals:
    void zmieniono();    // dodano albo usunięto operację

private:
    bool zapisz(QString* blad) const;
    QString noweId();

    QString m_plik;
    QString m_oddzial;
    qint64 m_ostatniNumer = 0;
    std::vector<Operacja> m_operacje;
    std::optional<Szyfr> m_szyfr;
};
