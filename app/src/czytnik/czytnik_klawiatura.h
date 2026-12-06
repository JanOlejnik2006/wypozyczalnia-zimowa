// Czytnik zastępczy – UID wpisany ręcznie, traktowany tak, jakby tag przyłożono do czytnika.
// Do testów bez ESP; w aplikacji dostępny tylko w trybie debugowania, równolegle z czytnikiem NFC.
// (Zwykłe używanie klawiatury – formularze, wyszukiwanie – nie ma z tą klasą nic wspólnego.)
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – CzytnikKlawiatura : Czytnik;
//   - POLIMORFIZM   – nadpisuje nazwa(), uruchom(), zatrzymaj().

#pragma once

#include "czytnik/czytnik.h"

class CzytnikKlawiatura : public Czytnik {
    Q_OBJECT

public:
    explicit CzytnikKlawiatura(QObject* rodzic = nullptr);

    QString nazwa() const override;                   // "Wpisywanie UID"
    bool uruchom(QString* blad = nullptr) override;
    void zatrzymaj() override;

public slots:
    // Normalizuje tekst (normalizujUid); gdy to poprawny UID i czytnik uruchomiony –
    // emituje tagOdczytany i zwraca true, inaczej false i opis w blad.
    bool wprowadz(const QString& tekst, QString* blad = nullptr);
};
