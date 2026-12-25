// Klucz dostępu (passkey, standard WebAuthn): sprawdzenie, co podpisało urządzenie klienta. Same obliczenia, bez bazy.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Podpis::Dane.
//
// Urządzenie trzyma klucz prywatny, serwer zna tylko publiczny. Przy logowaniu serwer losuje wyzwanie, a urządzenie
// podpisuje je razem z adresem strony, po odcisku palca, twarzy albo PIN-ie. Dlatego podrobiona strona nic nie zyska,
// a z bazy nie da się wykraść niczego, czym można się zalogować.
// Podpisy liczy OpenSSL; bez niego (Windows) logowania kluczem nie ma, reszta strony działa tak samo.

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

class Podpis {
public:
    // adresStrony – np. https://narty.pl; klucze działają tylko pod nim
    explicit Podpis(const QString& adresStrony);

    static bool dostepny();   // program zbudowany z OpenSSL
    QString domena() const { return m_domena; }

    // Klasa wewnętrzna: co urządzenie napisało o sobie
    struct Dane {
        QByteArray id;        // numer klucza; tylko przy dodawaniu
        qint64 licznik = 0;   // ile razy klucz podpisał; 0 = urządzenie nie liczy
    };

    // Nowy klucz: poprawny = wyzwanie, strona i klucz publiczny (DER) są w porządku
    bool nowy(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const QByteArray& klucz,
              const QByteArray& wyzwanie, Dane& dane) const;
    bool logowanie(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const QByteArray& klucz,
                   const QByteArray& podpis, const QByteArray& wyzwanie, Dane& dane) const;

    static QByteArray wyzwanie(const QByteArray& daneKlienta);   // jakie wyzwanie podpisano (jeszcze niesprawdzone)

private:
    bool zgodne(const QByteArray& daneKlienta, const QByteArray& daneUrzadzenia, const char* rodzaj,
                const QByteArray& wyzwanie, Dane& dane) const;

    QString m_adresStrony;
    QString m_domena;
};
