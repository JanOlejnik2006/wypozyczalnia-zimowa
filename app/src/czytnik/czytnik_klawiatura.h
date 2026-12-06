// Czytnik zastępczy – UID wpisany ręcznie w GUI (testy i prezentacja bez ESP).
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – CzytnikKlawiatura : Czytnik;
//   - POLIMORFIZM   – nadpisuje nazwa(), uruchom(), zatrzymaj(), gotowy().

#pragma once

#include "czytnik/czytnik.h"

class CzytnikKlawiatura : public Czytnik {
    Q_OBJECT

public:
    explicit CzytnikKlawiatura(QObject* rodzic = nullptr);

    QString nazwa() const override;                   // "Klawiatura"
    bool uruchom(QString* blad = nullptr) override;
    void zatrzymaj() override;
    bool gotowy() const override;

public slots:
    // Wywoływane przez pole tekstowe w GUI. Normalizuje tekst (normalizujUid); gdy to poprawny UID
    // i czytnik uruchomiony – emituje tagOdczytany i zwraca true, inaczej stanZmieniony z opisem i false.
    bool wprowadz(const QString& tekst);

private:
    bool m_uruchomiony = false;
};
