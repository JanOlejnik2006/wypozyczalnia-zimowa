// Cennik – stawki dla każdego typu sprzętu, wczytywane z pliku.
//
// Wymagania prowadzącego:
//   - KLASY WEWNĘTRZNE – Cennik::Stawka (stawki jednego typu sprzętu), Cennik::Komplet (rabat za zestaw),
//                        Cennik::Oplaty (dopłaty między oddziałami), Cennik::Zasady, Cennik::Naprawa, Cennik::Rabat.
//
// Plik cennik.txt: typ;cena_dzien;kaucja;kara_dzien;kara_uszkodzenie;kara_zgubienie;cena_godzina;cena_weekend;cena_tydzien
//   kara_dzien   – za każdy dzień spóźnienia (za sztukę)
//   cena_weekend – za sobotę i za niedzielę (za każdy z tych dni), cena_tydzien – za 7 dni
//   trzy ostatnie kolumny mogą nie wystąpić – wtedy działa sama stawka dzienna
// Plik oplaty.txt: nazwa;kwota – zwrot_w_innym_oddziale, zamowienie_z_innego_oddzialu
//   (za sztukę); brak pliku = bez dopłat
// Plik komplety.txt: nazwa;typy;rabat_procent, np. "Komplet narciarski;narty+buty+kask;10"
// Plik zasady.txt: nazwa;wartosc – staly_klient_od, staly_klient_rabat, przeglad_co, blokada_minut; 0 albo brak = wyłączone
// Plik naprawy.txt: typ;nazwa;kwota – drobne naprawy do wyboru przy zwrocie uszkodzonego sprzętu

#pragma once

#include <QMap>
#include <QString>
#include <QStringList>
#include <vector>

class Cennik {
public:
    // Klasa wewnętrzna: stawki jednego typu sprzętu (kwoty w zł)
    struct Stawka {
        double cenaDzien = 0.0;
        double kaucja = 0.0;
        double karaDzien = 0.0;
        double karaUszkodzenie = 0.0;
        double karaZgubienie = 0.0;
        // Stawki innych taryf; 0 = nie ma takiej stawki
        double cenaGodzina = 0.0;
        double cenaWeekend = 0.0;   // za jeden dzień weekendu
        double cenaTydzien = 0.0;   // za 7 dni
    };

    // Klasa wewnętrzna: zestaw typów sprzętu wypożyczany razem taniej
    struct Komplet {
        QString nazwa;
        QStringList typy;           // po jednej sztuce każdego typu
        double rabatProcent = 0.0;  // od ceny wypożyczenia (nie od kaucji)
    };

    // Klasa wewnętrzna: dopłaty przy współpracy oddziałów (zł za sztukę)
    struct Oplaty {
        double zwrotWInnymOddziale = 0.0;
        double zamowienie = 0.0;            // sprowadzenie sprzętu z innego oddziału
    };

    // Klasa wewnętrzna: ustawienia pracy wypożyczalni; 0 = wyłączone
    struct Zasady {
        int stalyKlientOd = 0;            // od tylu zakończonych wypożyczeń
        double stalyKlientRabat = 0.0;    // procent
        int przegladCo = 0;               // narty i snowboard: serwis co tyle wypożyczeń
        int blokadaMinut = 0;             // blokada programu po tylu minutach bez ruchu
    };

    // Klasa wewnętrzna: jedna pozycja z cennika drobnych napraw
    struct Naprawa {
        QString typ;
        QString nazwa;
        double kwota = 0.0;
    };

    // Klasa wewnętrzna: rabat ręczny albo dla stałego klienta – od ceny, nie od kaucji
    struct Rabat {
        double procent = 0.0;
        QString powod;
    };

    void ustaw(const QString& typ, const Stawka& stawka);
    bool zawiera(const QString& typ) const;
    Stawka stawka(const QString& typ) const;   // dla nieznanego typu – same zera
    QStringList typy() const;
    bool pusty() const;

    void dodajKomplet(const Komplet& komplet);
    const std::vector<Komplet>& komplety() const;

    void ustawOplaty(const Oplaty& oplaty);
    const Oplaty& oplaty() const;

    void ustawZasady(const Zasady& zasady);
    const Zasady& zasady() const;

    void dodajNaprawe(const Naprawa& naprawa);
    const std::vector<Naprawa>& naprawy() const;

private:
    QMap<QString, Stawka> m_stawki;   // typ → stawki
    std::vector<Komplet> m_komplety;  // w kolejności z pliku
    Oplaty m_oplaty;
    Zasady m_zasady;
    std::vector<Naprawa> m_naprawy;
};
