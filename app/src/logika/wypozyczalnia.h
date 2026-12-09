// Wypożyczalnia – logika jednego oddziału: sprzęt, klienci, wypożyczenia, zwroty, kary.
// GUI woła tylko tę klasę; ta trzyma dane w pamięci i po każdej zmianie zapisuje je przez Repozytorium.
//
// Wymagania prowadzącego:
//   - POLIMORFIZM        – korzysta z Repozytorium&, StrategiaCeny i Sprzet przez klasy bazowe;
//   - KLASY WEWNĘTRZNE   – Wypozyczalnia::Wycena, Wypozyczalnia::WynikZwrotu.
//
// Ustalenia MVP:
//   - klient z przeterminowanym wypożyczeniem – tylko ostrzeżenie (maPrzeterminowane), nie blokada;
//   - okres = liczba dni (co najmniej 1);
//   - płatność = tylko kwota;
//   - nieznany tag = komunikat w blad; nowy sprzęt dodaje się osobno (dodajSprzet);
//   - "dzisiaj" zawsze z Zegar (symulowany czas).
//
// Synchronizacja: po ustawKolejke() każda udana zmiana trafia też do KolejkaSync (wysyła ją SerwerSupabase).
//
// Metody zmieniające dane: true = udało się i zapisano; false = nic nie zmieniono, opis w blad.

#pragma once

#include <QDate>
#include <QString>
#include <QStringList>
#include <memory>
#include <vector>

#include "model/cennik.h"
#include "model/klient.h"
#include "model/sprzet.h"
#include "model/wypozyczenie.h"

class KolejkaSync;
class Repozytorium;
class StrategiaCeny;
class Zegar;

class Wypozyczalnia {
public:
    // Klasa wewnętrzna: podsumowanie przed zatwierdzeniem wypożyczenia
    struct Wycena {
        double cena = 0.0;      // suma cen wszystkich sztuk za cały okres
        double kaucja = 0.0;
        double razem = 0.0;     // cena + kaucja – do zapłaty przy wypożyczeniu
    };

    // Klasa wewnętrzna: wynik zwrotu (lub zgłoszenia zgubienia) jednej sztuki
    struct WynikZwrotu {
        QString idWypozyczenia;
        int dniSpoznienia = 0;
        double karaSpoznienie = 0.0;
        double karaUszkodzenie = 0.0;   // albo za zgubienie
        double kara = 0.0;              // suma kar tej sztuki
        bool wszystkoZwrocone = false;  // to była ostatnia sztuka – wypożyczenie zamknięte
        double rozliczenie = 0.0;       // gdy wszystkoZwrocone: kaucja − suma kar
                                        // (> 0 zwrot dla klienta, < 0 dopłata klienta)
    };

    Wypozyczalnia(Repozytorium& repozytorium, const Zegar& zegar, const QString& oddzial);
    ~Wypozyczalnia();

    Wypozyczalnia(const Wypozyczalnia&) = delete;
    Wypozyczalnia& operator=(const Wypozyczalnia&) = delete;

    // Wczytuje wszystko z repozytorium i tworzy strategię ceny (CenaDzienna)
    bool wczytaj(QString* blad = nullptr);

    // Kolejka operacji do wysłania na serwer; nullptr = bez synchronizacji (np. w testach)
    void ustawKolejke(KolejkaSync* kolejka);

    QString oddzial() const;
    const Zegar& zegar() const;
    const Cennik& cennik() const;
    const StrategiaCeny& strategia() const;

    // --- Sprzęt ---
    const std::vector<std::unique_ptr<Sprzet>>& sprzet() const;
    const Sprzet* znajdzSprzet(const QString& uid) const;      // nullptr = nieznany tag
    bool dodajSprzet(std::unique_ptr<Sprzet> nowy, QString* blad = nullptr);   // UID unikalny i poprawny
    bool zmienStan(const QString& uid, StanSprzetu stan, QString* blad = nullptr);

    // --- Klienci ---
    const std::vector<Klient>& klienci() const;
    const Klient* znajdzKlienta(const QString& id) const;
    std::vector<const Klient*> szukajKlientow(const QString& fraza) const;   // telefon lub nazwisko
    bool dodajKlienta(const QString& imie, const QString& nazwisko, const QString& telefon,
                      QString* idNowego = nullptr, QString* blad = nullptr);
    bool maPrzeterminowane(const QString& idKlienta) const;  // do ostrzeżenia przy wypożyczeniu

    // --- Wypożyczenie ---
    // Sprawdzenie zeskanowanej sztuki: nullptr + blad, gdy nieznany tag albo sprzęt niedostępny
    const Sprzet* sprzetDoWypozyczenia(const QString& uid, QString* blad = nullptr) const;
    Wycena wycen(const QStringList& uidy, int dni) const;
    bool wypozycz(const QString& idKlienta, const QStringList& uidy, int dni,
                  QString* idNowego = nullptr, QString* blad = nullptr);
    bool przedluz(const QString& idWypozyczenia, int dodatkoweDni,
                  double* doplata = nullptr, QString* blad = nullptr);

    // --- Zwrot ---
    // Otwarte wypożyczenie, w którym jest niezwrócona sztuka o tym UID (nullptr = brak)
    const Wypozyczenie* wypozyczenieSprzetu(const QString& uid) const;
    bool zwroc(const QString& uid, bool uszkodzony,
               WynikZwrotu* wynik = nullptr, QString* blad = nullptr);
    bool zglosZgubienie(const QString& uid,
                        WynikZwrotu* wynik = nullptr, QString* blad = nullptr);

    // --- Listy (także dla raportów) ---
    const std::vector<Wypozyczenie>& wypozyczenia() const;
    const Wypozyczenie* znajdzWypozyczenie(const QString& id) const;
    std::vector<const Wypozyczenie*> otwarte() const;
    std::vector<const Wypozyczenie*> przeterminowane() const;   // wg zegar().dzis()

private:
    bool zapiszWszystko(QString* blad);
    // Dopisuje operację do kolejki: wiersze podanych sztuk sprzętu i (gdy jest) wypożyczenia z pozycjami
    void zglos(const QString& typ, const QString& uid, const QStringList& uidySprzetu,
               const Wypozyczenie* wypozyczenie = nullptr);
    QString noweIdWypozyczenia() const;    // "<ODDZIAL>-000123"
    QString noweIdKlienta() const;         // "K000001"
    Sprzet* sprzetDoZmiany(const QString& uid);
    Wypozyczenie* wypozyczenieDoZmiany(const QString& uid);
    // Wspólne dla zwroc() i zglosZgubienie(): kary, data zwrotu, nowy stan, ewentualne zamknięcie
    bool zakonczSztuke(const QString& uid, StanSprzetu nowyStan, WynikZwrotu* wynik, QString* blad);

    Repozytorium& m_repozytorium;
    const Zegar& m_zegar;
    QString m_oddzial;

    std::vector<std::unique_ptr<Sprzet>> m_sprzet;
    std::vector<Klient> m_klienci;
    std::vector<Wypozyczenie> m_wypozyczenia;
    Cennik m_cennik;
    std::unique_ptr<StrategiaCeny> m_strategia;
    KolejkaSync* m_kolejka = nullptr;
};
