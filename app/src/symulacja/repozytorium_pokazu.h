// Repozytorium na czas pokazu. Na co dzień tylko przekazuje wszystko prawdziwemu repozytorium. W czasie pokazu
// do prawdziwych danych dokłada wymyślone, a zapisy przepadają, więc w plikach nic się nie zmienia.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – RepozytoriumPokazu : Repozytorium;
//   - POLIMORFIZM   – Wypozyczalnia ma Repozytorium& i nie wie, że w czasie pokazu nic się nie zapisuje.

#pragma once

#include <memory>

#include "dane/repozytorium.h"

class DanePokazu;

class RepozytoriumPokazu : public Repozytorium {
public:
    explicit RepozytoriumPokazu(Repozytorium& prawdziwe);

    // Po zacznij() i zakoncz() Wypozyczalnia musi wczytać dane od nowa
    void zacznij(std::shared_ptr<const DanePokazu> dane);
    void zakoncz();
    bool pokaz() const;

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
    Repozytorium& m_prawdziwe;
    std::shared_ptr<const DanePokazu> m_dane;   // puste = nie ma pokazu
};
