// Wypożyczenie odczytane z serwera – klient wypożyczył sprzęt w innym oddziale, a oddaje go tutaj.
//
// Wymagania prowadzącego:
//   - POLIMORFIZM – sztuki jako std::unique_ptr<Sprzet>; kary liczy dla nich Wypozyczalnia
//                   przez StrategiaCeny&, tak samo jak dla własnych.
//
// Terminy, spóźnienie i sumy liczy zwykłe Wypozyczenie (w środku) – ta klasa dokłada to,
// czego oddział nie ma u siebie w plikach: klienta i sprzęt.

#pragma once

#include <QJsonObject>
#include <QString>
#include <memory>
#include <vector>

#include "model/sprzet.h"
#include "model/wypozyczenie.h"

class ObceWypozyczenie {
public:
    // wiersz – wiersz tabeli wypozyczenia z dołączonymi pozycjami i sprzętem:
    //   select=*,pozycje_wypozyczenia(*,sprzet(*))
    // nullptr + blad, gdy brakuje danych
    static std::unique_ptr<ObceWypozyczenie> zJson(const QJsonObject& wiersz, QString* blad = nullptr);

    const Wypozyczenie& wypozyczenie() const;
    QString klient() const;                          // "Anna Nowak, tel. 600100200"
    const Sprzet* sprzet(const QString& uid) const;  // nullptr, gdy tej sztuki tu nie ma

    // Zwrot jednej sztuki; po ostatniej wypożyczenie się zamyka
    void zwroc(const QString& uid, const QDate& data, double kara, const QString& pracownik);

    // Wiersz tabeli wypozyczenia do odesłania na serwer – jak przyszedł, z aktualnym statusem
    QJsonObject wierszWypozyczenia() const;

private:
    Wypozyczenie m_wypozyczenie;
    QString m_klient;
    QJsonObject m_wiersz;
    std::vector<std::unique_ptr<Sprzet>> m_sprzet;
};
