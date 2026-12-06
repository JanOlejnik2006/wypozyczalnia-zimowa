// Czytnik – źródło UID-ów sprzętu, niezależnie od tego, skąd pochodzą.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – nazwa(), uruchom(), zatrzymaj(), gotowy() czysto wirtualne;
//   - DZIEDZICZENIE      – CzytnikSerial (czytnik NFC przez USB), CzytnikKlawiatura (UID wpisany ręcznie);
//   - POLIMORFIZM        – GUI trzyma Czytnik* i łączy się z sygnałem tagOdczytany, nie wiedząc,
//                          który czytnik działa (można testować bez ESP).
//
// Tryb pracy (wypożyczenie / zwrot) wybiera GUI – czytnik tylko podaje UID.

#pragma once

#include <QObject>
#include <QString>

class Czytnik : public QObject {
    Q_OBJECT

public:
    explicit Czytnik(QObject* rodzic = nullptr);
    ~Czytnik() override = default;

    virtual QString nazwa() const = 0;                    // np. "Czytnik NFC (USB)", "Klawiatura"
    virtual bool uruchom(QString* blad = nullptr) = 0;
    virtual void zatrzymaj() = 0;
    virtual bool gotowy() const = 0;                      // można skanować

    // UID z dowolnego źródła → postać jak w plikach: bez spacji i ':', wielkie litery ("6c b3:dc 42" → "6CB3DC42")
    static QString normalizujUid(const QString& tekst);

    // Czy to poprawny UID naklejki: 8–20 znaków HEX (4–10 bajtów), parzysta liczba, po normalizacji
    static bool poprawnyUid(const QString& uid);

signals:
    void tagOdczytany(const QString& uid);                // HEX wielkimi literami, np. "6CB3DC42"
    void stanZmieniony(const QString& opis);              // do paska stanu: "gotowy", "brak czytnika"…
};
