// Czytnik NFC (ESP32-C6 + PN532) przez USB – opakowuje PolaczenieCzytnika.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – CzytnikSerial : Czytnik;
//   - POLIMORFIZM   – nadpisuje nazwa(), uruchom(), zatrzymaj(), gotowy().
//
// Uwaga: otwarcie portu restartuje ESP – gotowy() dopiero po READY (sygnał gotowyDoPracy).

#pragma once

#include "czytnik/czytnik.h"
#include "polaczenie_czytnika.h"

class CzytnikSerial : public Czytnik {
    Q_OBJECT

public:
    // ustawieniePortu – wartość port_czytnika z config.txt: "auto" albo nazwa portu
    explicit CzytnikSerial(const QString& ustawieniePortu = "auto", QObject* rodzic = nullptr);

    QString nazwa() const override;
    bool uruchom(QString* blad = nullptr) override;   // znajduje port i łączy się
    void zatrzymaj() override;
    bool gotowy() const override;

private:
    PolaczenieCzytnika m_polaczenie;
    QString m_ustawieniePortu;
};
