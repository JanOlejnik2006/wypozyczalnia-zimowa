// Czytnik NFC (ESP32-C6 + PN532) przez USB – opakowuje PolaczenieCzytnika.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – CzytnikSerial : Czytnik;
//   - POLIMORFIZM   – nadpisuje nazwa(), uruchom(), zatrzymaj().
//
// Po uruchomieniu czytnik sam pilnuje połączenia (co 2 s):
//   - brak czytnika → czeka i łączy się sam, gdy zostanie podłączony (port otwierany raz, nie w kółko);
//   - po otwarciu portu ESP się restartuje – Gotowy dopiero po READY; brak READY przez 8 s = Problem
//     (zwykle zawieszony PN532 – pomaga odłączenie i podłączenie USB, bez tagu na czytniku);
//   - gotowy czytnik dostaje co 5 s PING; brak jakiejkolwiek odpowiedzi przez 12 s = Problem;
//   - ERR:… z czytnika (np. ERR:NO_PN532) = Problem;
//   - 3 lub więcej rozłączeń w ciągu minuty = Problem (kabel, gniazdo USB).

#pragma once

#include <QList>
#include <QTimer>

#include "czytnik/czytnik.h"
#include "polaczenie_czytnika.h"

class CzytnikSerial : public Czytnik {
    Q_OBJECT

public:
    // ustawieniePortu – wartość port_czytnika z config.txt: "auto" albo nazwa portu
    explicit CzytnikSerial(const QString& ustawieniePortu = "auto", QObject* rodzic = nullptr);

    QString nazwa() const override;                   // "Czytnik NFC"
    bool uruchom(QString* blad = nullptr) override;   // false = czytnika jeszcze nie ma (dalej czeka)
    void zatrzymaj() override;

    // Ponowne połączenie na żądanie (przycisk "Połącz ponownie")
    void polaczPonownie();

private:
    void kontrola();                     // co 2 s: łączenie, ocena stanu, PING
    bool sprobujPolaczyc(QString* blad);
    void ocenStan();
    int rozlaczeniaWOstatniejMinucie();
    QString opisBraku() const;

    PolaczenieCzytnika m_polaczenie;
    QString m_ustawieniePortu;
    QTimer m_zegarKontroli;
    bool m_uruchomiony = false;

    qint64 m_czasPolaczenia = 0;         // ms od epoki – otwarcie portu
    qint64 m_ostatniaLinia = 0;          // ostatnia linia od czytnika
    qint64 m_ostatniPing = 0;
    qint64 m_nastepnaProba = 0;          // nie łączyć przed tą chwilą (po błędzie / odłączeniu)
    bool m_bladModulu = false;           // czytnik przysłał ERR:…
    bool m_bladOtwarcia = false;         // ostatnia próba otwarcia portu nieudana
    QString m_ostatniBlad;
    QList<qint64> m_rozlaczenia;         // nieplanowane rozłączenia
};
