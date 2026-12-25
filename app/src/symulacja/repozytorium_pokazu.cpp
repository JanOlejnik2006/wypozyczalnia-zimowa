#include "symulacja/repozytorium_pokazu.h"

#include "symulacja/dane_pokazu.h"

namespace {

std::unique_ptr<Sprzet> kopia(const Sprzet& sztuka)
{
    std::unique_ptr<Sprzet> nowa = Sprzet::utworz(sztuka.typ(), sztuka.uid(), sztuka.nazwa());
    nowa->ustawCechy(sztuka.cechyTekst());
    nowa->ustawStan(sztuka.stan());
    nowa->ustawOddzial(sztuka.oddzial());
    nowa->ustawLokalizacje(sztuka.lokalizacja());
    return nowa;
}

}  // namespace

RepozytoriumPokazu::RepozytoriumPokazu(Repozytorium& prawdziwe) : m_prawdziwe(prawdziwe) {}

void RepozytoriumPokazu::zacznij(std::shared_ptr<const DanePokazu> dane)
{
    m_dane = std::move(dane);
}

void RepozytoriumPokazu::zakoncz()
{
    m_dane.reset();
}

bool RepozytoriumPokazu::pokaz() const
{
    return m_dane != nullptr;
}

QString RepozytoriumPokazu::opis() const
{
    return m_prawdziwe.opis() + (pokaz() ? " + dane pokazu, bez zapisywania" : "");
}

// ------------------------------------------------------------------ wczytanie

bool RepozytoriumPokazu::wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& wynik, QString* blad)
{
    if (!m_prawdziwe.wczytajSprzet(wynik, blad)) {
        return false;
    }
    if (pokaz()) {
        for (const std::unique_ptr<Sprzet>& sztuka : m_dane->sprzet()) wynik.push_back(kopia(*sztuka));
    }
    return true;
}

bool RepozytoriumPokazu::wczytajKlientow(std::vector<Klient>& wynik, QString* blad)
{
    if (!m_prawdziwe.wczytajKlientow(wynik, blad)) {
        return false;
    }
    if (pokaz()) wynik.insert(wynik.end(), m_dane->klienci().begin(), m_dane->klienci().end());
    return true;
}

bool RepozytoriumPokazu::wczytajWypozyczenia(std::vector<Wypozyczenie>& wynik, QString* blad)
{
    if (!m_prawdziwe.wczytajWypozyczenia(wynik, blad)) {
        return false;
    }
    if (pokaz()) wynik.insert(wynik.end(), m_dane->wypozyczenia().begin(), m_dane->wypozyczenia().end());
    return true;
}

bool RepozytoriumPokazu::wczytajCennik(Cennik& wynik, QString* blad)
{
    return m_prawdziwe.wczytajCennik(wynik, blad);
}

bool RepozytoriumPokazu::wczytajPracownikow(std::vector<Pracownik>& wynik, QString* blad)
{
    return m_prawdziwe.wczytajPracownikow(wynik, blad);
}

bool RepozytoriumPokazu::wczytajOddzialy(std::vector<Oddzial>& wynik, QString* blad)
{
    return m_prawdziwe.wczytajOddzialy(wynik, blad);
}

bool RepozytoriumPokazu::wczytajPlatnosci(std::vector<Platnosc>& wynik, QString* blad)
{
    return m_prawdziwe.wczytajPlatnosci(wynik, blad);
}

bool RepozytoriumPokazu::wczytajTabele(Tabela tabela, std::vector<QStringList>& wynik, QString* blad)
{
    return m_prawdziwe.wczytajTabele(tabela, wynik, blad);
}

// ------------------------------------------------------------------ zapis: w czasie pokazu udaje, że się udało

bool RepozytoriumPokazu::zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& sprzet, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszSprzet(sprzet, blad);
}

bool RepozytoriumPokazu::zapiszKlientow(const std::vector<Klient>& klienci, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszKlientow(klienci, blad);
}

bool RepozytoriumPokazu::zapiszWypozyczenia(const std::vector<Wypozyczenie>& wypozyczenia, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszWypozyczenia(wypozyczenia, blad);
}

bool RepozytoriumPokazu::zapiszPlatnosci(const std::vector<Platnosc>& platnosci, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszPlatnosci(platnosci, blad);
}

bool RepozytoriumPokazu::zapiszCennik(const Cennik& cennik, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszCennik(cennik, blad);
}

bool RepozytoriumPokazu::zapiszPracownikow(const std::vector<Pracownik>& pracownicy, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszPracownikow(pracownicy, blad);
}

bool RepozytoriumPokazu::zapiszOddzialy(const std::vector<Oddzial>& oddzialy, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszOddzialy(oddzialy, blad);
}

bool RepozytoriumPokazu::zapiszTabele(Tabela tabela, const std::vector<QStringList>& wiersze, QString* blad)
{
    return pokaz() || m_prawdziwe.zapiszTabele(tabela, wiersze, blad);
}
