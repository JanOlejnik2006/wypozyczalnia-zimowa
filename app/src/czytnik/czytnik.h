// Czytnik – źródło UID-ów sprzętu, niezależnie od tego, skąd pochodzą.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – nazwa(), uruchom(), zatrzymaj() czysto wirtualne;
//   - DZIEDZICZENIE      – CzytnikSerial (czytnik NFC przez USB), CzytnikKlawiatura (UID wpisany ręcznie);
//   - POLIMORFIZM        – okno obsługuje oba czytniki przez Czytnik* (te same sygnały i stany).
//
// Tryb pracy (wypożyczenie / zwrot) wybiera GUI – czytnik tylko podaje UID.

#pragma once

#include <QObject>
#include <QString>

class Czytnik : public QObject {
    Q_OBJECT

public:
    enum class Stan {
        Zatrzymany,   // nieuruchomiony
        Brak,         // urządzenia nie ma (np. odłączony USB) – czeka na podłączenie
        Laczenie,     // podłączony, czeka na gotowość
        Gotowy,       // można skanować
        Problem,      // podłączony, ale coś jest nie tak (opis w opisStanu)
    };

    explicit Czytnik(QObject* rodzic = nullptr);
    ~Czytnik() override = default;

    virtual QString nazwa() const = 0;                    // np. "Czytnik NFC", "Wpisywanie UID"
    virtual bool uruchom(QString* blad = nullptr) = 0;
    virtual void zatrzymaj() = 0;

    Stan stan() const;
    QString opisStanu() const;                            // np. "gotowy (cu.usbmodem3101)"
    bool gotowy() const;                                  // stan() == Gotowy

    // UID z dowolnego źródła → postać jak w plikach: bez spacji i ':', wielkie litery ("6c b3:dc 42" → "6CB3DC42")
    static QString normalizujUid(const QString& tekst);

    // Czy to poprawny UID naklejki: 8–20 znaków HEX (4–10 bajtów), parzysta liczba, po normalizacji
    static bool poprawnyUid(const QString& uid);

signals:
    void tagOdczytany(const QString& uid);                // HEX wielkimi literami, np. "6CB3DC42"
    void stanZmieniony(Czytnik::Stan stan, const QString& opis);

protected:
    // Zapamiętuje stan i emituje stanZmieniony (tylko gdy coś się zmieniło)
    void ustawStan(Stan stan, const QString& opis);

private:
    Stan m_stan = Stan::Zatrzymany;
    QString m_opisStanu = "zatrzymany";
};
