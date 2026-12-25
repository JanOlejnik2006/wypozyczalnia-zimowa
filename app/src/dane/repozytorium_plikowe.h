// Dane w plikach tekstowych – "baza danych" programu.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – RepozytoriumPlikowe : Repozytorium;
//   - POLIMORFIZM   – nadpisuje wszystkie metody wczytaj/zapisz; cechy sprzętu zapisuje
//                     przez wirtualne Sprzet::cechyTekst() / ustawCechy();
//   - ODCZYT Z PLIKÓW TEKSTOWYCH i ZAPIS DO PLIKU.
//
// Format: jeden rekord w linii, pola rozdzielone ';', UTF-8. Puste linie i linie od '#' są pomijane.
//   sprzet.txt        uid;typ;nazwa;stan;oddzial;lokalizacja;cechy
//   klienci.txt       id;imie;nazwisko;telefon;konto;wzrost;but;din;opiekun      konto na stronie WWW, puste = bez konta
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status;taryfa;godzina_od;godziny;pracownik;uwagi
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara;pracownik    pracownik = kto przyjął zwrot
//   cennik.txt        typ;cena_dzien;kaucja;kara_dzien;kara_uszkodzenie;kara_zgubienie;cena_godzina;cena_weekend;cena_tydzien
//   komplety.txt      nazwa;typy;rabat_procent                    typy rozdzielone '+'
//   oplaty.txt        nazwa;kwota
//   zasady.txt        nazwa;wartosc                              ustawienia pracy (model/cennik.h)
//   naprawy.txt       typ;nazwa;kwota
//   platnosci.txt     czas;wypozyczenie;kwota;forma;opis;pracownik
//   pracownicy.txt    login;imie;nazwisko;skrot_pin
//   oddzialy.txt      id;telefon;szerokosc;dlugosc;godziny        informacje na stronę WWW (model/oddzial.h)
//   firma.txt         klucz=wartość                               dane firmy na stronę WWW (czyta je www/strony.h)
// Nazwiska, telefony i inne dane osobowe są w plikach zaszyfrowane (dane/szyfr.h); czytelne też się wczytają.
// Starsze pliki bez ostatnich kolumn (klienci.txt: 5, wypozyczenia.txt: 5, pozycje.txt: 1, cennik.txt: 3) też się wczytują.
//
// Odczyt i zapis podzielone na dwa pliki: repozytorium_plikowe.cpp (Jan: przygotowanie, rekordy, sprzęt, cennik, oddziały)
// i repozytorium_plikowe_wypozyczenia.cpp (Mateusz: klienci, wypożyczenia, pozycje).
//
// Dane robocze leżą w app/dane/ (poza repo). Przy pierwszym uruchomieniu przygotuj() kopiuje tam
// pliki z app/dane_przykladowe/ – testy nie zmieniają plików w repo.

#pragma once

#include <QDate>
#include <QStringList>
#include <optional>

#include "dane/repozytorium.h"
#include "dane/szyfr.h"

class RepozytoriumPlikowe : public Repozytorium {
public:
    explicit RepozytoriumPlikowe(const QString& folderDanych = "dane",
                                 const QString& folderPrzykladowy = "dane_przykladowe");

    // Tworzy folder danych; brakujące pliki kopiuje z folderu przykładowego, zamieniając {dzis-3}
    // na datę sprzed 3 dni. Przykładowe wypożyczenia tylko do zupełnie nowych danych – odwołują się
    // do przykładowego sprzętu i klientów, więc nie pasowałyby do istniejących.
    // oddzial – gdy przykładowy sprzęt należy do innego oddziału, nie jest kopiowany
    // (sprzęt tego oddziału przyjdzie z serwera); pusty = kopiowany zawsze.
    bool przygotuj(QString* blad = nullptr, const QString& oddzial = {});

    // Codzienna kopia plików do <folder danych>/kopie/RRRR-MM-DD, raz na dzień; starsze niż DNI_KOPII znikają,
    // żeby dane usuniętego klienta nie zostawały w nich na zawsze. Wołać po udanym wczytaniu.
    bool zrobKopie(const QDate& dzis, QString* blad = nullptr) const;
    static constexpr int DNI_KOPII = 14;
    QStringList kopie() const;   // nazwy folderów z kopiami, najnowsza pierwsza
    // Kopiuje pliki z kopii na miejsce obecnych, a obecne odkłada najpierw do osobnej kopii. Kolejka na serwer
    // zostaje obecna. Potem trzeba wczytać dane od nowa.
    bool przywrocKopie(const QString& nazwa, QString* blad = nullptr) const;

    // Dane osobowe (kolumny z dane/szyfrowanie_plikow.h) zapisuje zaszyfrowane; bez szyfru – zwykłym tekstem.
    void ustawSzyfr(const Szyfr& szyfr) { m_szyfr = szyfr; }

    QString opis() const override;

    bool wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& wynik, QString* blad = nullptr) override;
    bool wczytajKlientow(std::vector<Klient>& wynik, QString* blad = nullptr) override;
    bool wczytajWypozyczenia(std::vector<Wypozyczenie>& wynik, QString* blad = nullptr) override;
    bool wczytajCennik(Cennik& wynik, QString* blad = nullptr) override;
    bool wczytajPracownikow(std::vector<Pracownik>& wynik, QString* blad = nullptr) override;
    bool wczytajOddzialy(std::vector<Oddzial>& wynik, QString* blad = nullptr) override;
    bool wczytajPlatnosci(std::vector<Platnosc>& wynik, QString* blad = nullptr) override;
    bool wczytajTabele(Tabela tabela, std::vector<QStringList>& wynik, QString* blad = nullptr) override;

    bool zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& sprzet, QString* blad = nullptr) override;
    bool zapiszKlientow(const std::vector<Klient>& klienci, QString* blad = nullptr) override;
    bool zapiszWypozyczenia(const std::vector<Wypozyczenie>& wypozyczenia, QString* blad = nullptr) override;
    bool zapiszPlatnosci(const std::vector<Platnosc>& platnosci, QString* blad = nullptr) override;
    bool zapiszCennik(const Cennik& cennik, QString* blad = nullptr) override;
    bool zapiszPracownikow(const std::vector<Pracownik>& pracownicy, QString* blad = nullptr) override;
    bool zapiszOddzialy(const std::vector<Oddzial>& oddzialy, QString* blad = nullptr) override;
    bool zapiszTabele(Tabela tabela, const std::vector<QStringList>& wiersze, QString* blad = nullptr) override;

private:
    // Klasa wewnętrzna: jeden rekord pliku – pola rozdzielone ';' i numer linii (do komunikatów o błędach)
    struct Rekord {
        int linia = 0;
        QStringList pola;
    };

    QString sciezka(const QString& plik) const;   // folderDanych/plik
    bool skopiujDane(const QString& nazwa, QString* blad) const;   // obecne pliki do kopie/<nazwa>

    // Rekordy pliku (bez pustych linii i komentarzy), pola przycięte.
    // Brak pliku = brak rekordów (true). liczbyPol: pierwsza = obecny format, kolejne = starsze,
    // z mniejszą liczbą kolumn; brakujące pola na końcu są dopisywane jako puste.
    bool wczytajRekordy(const QString& plik, const QList<int>& liczbyPol, std::vector<Rekord>& rekordy,
                        QString* blad) const;
    bool kopiujPrzyklad(const QString& plik, QString* blad) const;
    bool przykladDlaOddzialu(const QString& oddzial) const;
    bool wczytajOplaty(Cennik& cennik, QString* blad) const;
    bool wczytajKomplety(Cennik& cennik, QString* blad) const;
    bool wczytajZasady(Cennik& cennik, QString* blad) const;
    bool wczytajNaprawy(Cennik& cennik, QString* blad) const;

    // Zapis całego pliku naraz (QSaveFile – przy błędzie stary plik zostaje).
    // Pierwsza linia: komentarz z nazwami kolumn. ';' i znaki nowej linii w polach zamieniane na spacje.
    bool zapiszRekordy(const QString& plik, const QString& kolumny, const std::vector<QStringList>& rekordy,
                       QString* blad) const;

    // Pomocnicze do pól
    static bool liczba(const QString& tekst, double& wynik);    // kropka dziesiętna, np. "60.00"
    static QString kwota(double wartosc);                       // zapis kwoty: "60.00"
    static QString opisBledu(const QString& plik, const Rekord& rekord, const QString& opis);   // "cennik.txt, linia 3: …"

    QString m_folderDanych;
    QString m_folderPrzykladowy;
    std::optional<Szyfr> m_szyfr;
};
