// Pracownik wypożyczalni – loguje się przy starcie aplikacji, a jego login zapisuje się
// przy wypożyczeniu i przy zwrocie każdej sztuki.
//
// Wymagania prowadzącego: – (zwykła klasa modelu danych)
//
// Plik pracownicy.txt: login;imie;nazwisko;skrot_pin;rola
//   skrot_pin – SHA-256 z tekstu "login:PIN" (w pliku nie ma samego PIN-u)
//   rola      – kierownik zmienia cennik, listę pracowników i przywraca kopie danych; puste = pracownik

#pragma once

#include <QString>

class Pracownik {
public:
    Pracownik() = default;
    Pracownik(const QString& login, const QString& imie, const QString& nazwisko, const QString& skrotPin,
              bool kierownik = false);

    QString login() const;
    QString imie() const;
    QString nazwisko() const;
    QString pelneNazwisko() const;            // "Anna Zawadzka"
    QString skrotPin() const;
    bool kierownik() const;
    bool pinPoprawny(const QString& pin) const;

    static QString skrot(const QString& login, const QString& pin);   // 64 znaki HEX

private:
    QString m_login;
    QString m_imie;
    QString m_nazwisko;
    QString m_skrotPin;
    bool m_kierownik = false;
};
