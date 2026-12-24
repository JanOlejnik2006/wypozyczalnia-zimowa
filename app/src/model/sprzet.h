// Sprzęt – jedna sztuka z naklejką NFC (UID naklejki = identyfikator sztuki).
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – typ(), cechyTekst(), ustawCechy(), opisCech() są czysto wirtualne;
//   - DZIEDZICZENIE      – Narty, Snowboard, Buty, Kask, Kijki (rodzaje_sprzetu.h);
//   - POLIMORFIZM        – reszta programu (Wypozyczalnia, Repozytorium, StrategiaCeny, GUI)
//                          trzyma sprzęt jako std::unique_ptr<Sprzet> / Sprzet& i nie wie,
//                          jaki to rodzaj; cechy zapisuje i odczytuje sama klasa pochodna.

#pragma once

#include <QString>
#include <memory>

enum class StanSprzetu {
    Dostepny,
    Wypozyczony,
    WTransporcie,
    WSerwisie,
    Uszkodzony,
    Zgubiony,
};

// Zapis stanu w plikach: "dostepny", "wypozyczony", "w_transporcie", "w_serwisie", "uszkodzony", "zgubiony"
QString stanNaTekst(StanSprzetu stan);
bool stanZTekstu(const QString& tekst, StanSprzetu& stan);   // false = nieznany tekst

// Do wyświetlenia w GUI, np. "w serwisie"
QString stanDoWyswietlenia(StanSprzetu stan);

class Sprzet {
public:
    Sprzet(const QString& uid, const QString& nazwa);
    virtual ~Sprzet() = default;

    // --- Czysto wirtualne – każdy rodzaj sprzętu ma własne ---

    // Typ sprzętu: "narty", "snowboard", "buty", "kask", "kijki" – też klucz w cenniku
    virtual QString typ() const = 0;

    // Cechy w pliku sprzet.txt (ostatnie pole), np. "dlugosc=170,din=8" albo "rozmiar=42"
    virtual QString cechyTekst() const = 0;

    // Odczyt cech z tekstu jak wyżej; false = brak wymaganej cechy lub zły format
    virtual bool ustawCechy(const QString& tekst) = 0;

    // Cechy do wyświetlenia, np. "170 cm, DIN 8"
    virtual QString opisCech() const = 0;

    // --- Wspólne dla wszystkich rodzajów ---

    QString uid() const;           // HEX wielkimi literami, np. "6CB3DC42"
    QString nazwa() const;
    StanSprzetu stan() const;
    QString oddzial() const;       // oddział macierzysty
    QString lokalizacja() const;   // oddział, w którym sprzęt teraz jest

    void ustawNazwe(const QString& nazwa);
    void ustawStan(StanSprzetu stan);
    void ustawOddzial(const QString& oddzial);
    void ustawLokalizacje(const QString& lokalizacja);

    bool dostepny() const;         // stan == Dostepny

    // Po wymianie zniszczonej naklejki sztuka ma nowy UID, a stary numer zostaje tylko dla dawnych wypożyczeń –
    // jako zgubiony, z dopiskiem w nazwie. Listy sprzętu i raporty go pomijają.
    void oznaczStaraNaklejke();
    bool staraNaklejka() const;

    // Fabryka: nowy obiekt właściwej klasy pochodnej wg typu ("narty" → Narty).
    // nullptr dla nieznanego typu. Cechy ustawia się potem przez ustawCechy().
    static std::unique_ptr<Sprzet> utworz(const QString& typ, const QString& uid, const QString& nazwa);

    // Poprawność UID sprawdza Czytnik::poprawnyUid (czytnik/czytnik.h)

private:
    QString m_uid;
    QString m_nazwa;
    StanSprzetu m_stan = StanSprzetu::Dostepny;
    QString m_oddzial;
    QString m_lokalizacja;
};
