// Klucz do danych klientów leży w sejfie systemu, a nie obok plików: Pęk kluczy (macOS), Secret Service, np. GNOME Keyring
// (Linux), DPAPI (Windows). Sejf otwiera się razem z kontem użytkownika komputera.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – SejfKluczy (czysto wirtualne odczytaj(), zapisz());
//   - DZIEDZICZENIE      – po jednej klasie na system (sejf_kluczy.cpp), w testach sejf w pamięci;
//   - POLIMORFIZM        – program zna tylko SejfKluczy&.

#pragma once

#include <QString>
#include <memory>

class SejfKluczy {
public:
    enum class Wynik {
        Jest,
        Brak,   // sejf działa, ale klucza w nim nie ma
        Blad    // nie wiadomo, czy klucz jest – nie wolno robić nowego
    };

    virtual ~SejfKluczy() = default;

    virtual Wynik odczytaj(QString& tajne, QString* blad = nullptr) = 0;
    virtual bool zapisz(const QString& tajne, QString* blad = nullptr) = 0;   // zastępuje poprzedni

    // Sejf systemu, na którym działa program; nazwa – pod jaką nazwą leży w nim klucz
    static std::unique_ptr<SejfKluczy> systemowy(const QString& nazwa = "wypozyczalnia-zimowa");
};
