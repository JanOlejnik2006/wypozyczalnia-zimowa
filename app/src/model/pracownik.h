// Pracownik wypożyczalni – loguje się przy starcie aplikacji, a jego login zapisuje się
// przy wypożyczeniu i przy zwrocie każdej sztuki.
//
// Wymagania prowadzącego: – (zwykła klasa modelu danych)
//
// Plik pracownicy.txt: login;imie;nazwisko;skrot_pin;rola
//   skrot_pin – SHA-256 z tekstu "login:PIN" (w pliku nie ma samego PIN-u); pusty = nowa osoba, ustawi PIN przy pierwszym logowaniu
//   rola      – puste = pracownik; kierownik zmienia cennik, pracowników i ich role;
//               administrator może wszystko, tylko on zmienia konta administratorów i przywraca kopie

#pragma once

#include <QString>

class Pracownik {
public:
    enum class Rola { Pracownik, Kierownik, Administrator };   // każda następna może to, co poprzednia

    Pracownik() = default;
    Pracownik(const QString& login, const QString& imie, const QString& nazwisko, const QString& skrotPin,
              Rola rola = Rola::Pracownik);

    QString login() const;
    QString imie() const;
    QString nazwisko() const;
    QString pelneNazwisko() const;            // "Anna Zawadzka"
    QString skrotPin() const;
    Rola rola() const;
    bool kierownik() const;                   // także administrator
    bool administrator() const;
    bool pinPoprawny(const QString& pin) const;
    bool maPin() const;                       // false = jeszcze się nie logował
    bool maLatwyPin() const;                  // np. przykładowy 1111

    static QString nazwaRoli(Rola rola);      // "kierownik"
    static QString skrot(const QString& login, const QString& pin);   // 64 znaki HEX
    static bool loginPoprawny(const QString& login);
    static QString problemPinu(const QString& pin);   // puste = PIN może być

private:
    QString m_login;
    QString m_imie;
    QString m_nazwisko;
    QString m_skrotPin;
    Rola m_rola = Rola::Pracownik;
};
