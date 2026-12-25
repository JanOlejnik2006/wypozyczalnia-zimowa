// Wypozyczalnia – ułatwienia przy ladzie: płatności, cofanie pomyłek, rabat stałego klienta, podpowiedzi.

#include "logika/wypozyczalnia.h"

#include <algorithm>
#include <cmath>

#include "dane/repozytorium.h"
#include "logika/strategia_ceny.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

// ------------------------------------------------------------------ rabat i podpowiedzi

Cennik::Rabat Wypozyczalnia::rabatStalegoKlienta(const QString& idKlienta) const
{
    const Cennik::Zasady& zasady = m_cennik.zasady();
    if (zasady.stalyKlientOd < 1 || zasady.stalyKlientRabat <= 0) {
        return {};
    }
    const auto ile = std::count_if(m_wypozyczenia.begin(), m_wypozyczenia.end(), [&idKlienta](const Wypozyczenie& w) {
        return w.idKlienta() == idKlienta && !w.otwarte() && !w.cofniete();
    });
    return ile >= zasady.stalyKlientOd ? Cennik::Rabat{zasady.stalyKlientRabat, "stały klient"} : Cennik::Rabat{};
}

Wypozyczalnia::Podpowiedz Wypozyczalnia::podpowiedzKompletu(const QStringList& uidy, int ile, const QString& taryfa) const
{
    Podpowiedz najlepsza;
    if (uidy.isEmpty()) {
        return najlepsza;
    }
    const Wycena teraz = wycen(uidy, ile, taryfa);
    for (const QString& typ : m_cennik.typy()) {
        // Cena zależy tylko od typu, więc wystarczy dowolna wolna sztuka
        const auto wolna = std::find_if(m_sprzet.begin(), m_sprzet.end(), [&](const std::unique_ptr<Sprzet>& s) {
            return s->typ() == typ && !uidy.contains(s->uid()) && sprzetDoWypozyczenia(s->uid());
        });
        if (wolna == m_sprzet.end()) continue;
        const Wycena zDodana = wycen(uidy + QStringList{(*wolna)->uid()}, ile, taryfa);
        const Podpowiedz nowa{typ, zDodana.cena - teraz.cena, zDodana.rabat - teraz.rabat};
        if (nowa.rabat > 0.005 && (najlepsza.typ.isEmpty() || nowa.doplata < najlepsza.doplata)) najlepsza = nowa;
    }
    return najlepsza;
}

QStringList Wypozyczalnia::podobneWolne(const QString& uid) const
{
    const Sprzet* wzor = znajdzSprzet(uid);
    if (!wzor) {
        return {};
    }
    const Rezerwacja::Pozycja szukana = Rezerwacja::pozycjaSprzetu(*wzor);
    constexpr double NIE_LICZBA = 1000.0;   // rozmiary literowe (kaski) – inny rozmiar nie jest „bliski”
    const auto odleglosc = [&szukana](const Rezerwacja::Pozycja& p) {
        if (p.rozmiar == szukana.rozmiar) return 0.0;
        bool ok1 = false;
        bool ok2 = false;
        const double roznica = std::abs(p.rozmiar.toDouble(&ok1) - szukana.rozmiar.toDouble(&ok2));
        return ok1 && ok2 ? roznica : NIE_LICZBA;
    };
    std::vector<std::pair<double, QString>> wolne;
    for (const std::unique_ptr<Sprzet>& s : m_sprzet) {
        const Rezerwacja::Pozycja p = Rezerwacja::pozycjaSprzetu(*s);
        if (s.get() == wzor || p.rodzaj != szukana.rodzaj || !sprzetDoWypozyczenia(s->uid())
            || !m_zaplecze->dlaKogo(s->uid()).isEmpty()) continue;
        if (odleglosc(p) < NIE_LICZBA) wolne.emplace_back(odleglosc(p), s->nazwa());
    }
    std::sort(wolne.begin(), wolne.end());
    QStringList nazwy;
    for (const auto& [ile, nazwa] : wolne) {
        if (!nazwy.contains(nazwa)) nazwy << nazwa;
        if (nazwy.size() == 3) break;
    }
    return nazwy;
}

// ------------------------------------------------------------------ płatności

bool Wypozyczalnia::dodajPlatnosc(const QString& idWypozyczenia, double kwota, FormaPlatnosci forma, const QString& opis,
                                  QString* blad)
{
    if (std::abs(kwota) < 0.005) {
        return true;
    }
    if (!moznaDodawac(blad)) {
        return false;
    }
    m_platnosci.push_back({m_zegar.teraz(), idWypozyczenia, std::round(kwota * 100.0) / 100.0, forma, opis, m_pracownik});
    if (!m_repozytorium.zapiszPlatnosci(m_platnosci, blad)) {
        m_platnosci.pop_back();
        return false;
    }
    return true;
}

const std::vector<Platnosc>& Wypozyczalnia::platnosci() const
{
    return m_platnosci;
}

// ------------------------------------------------------------------ cofanie

Wypozyczalnia::Operacja::Operacja(Wypozyczalnia& wypozyczalnia, const QString& opis) : m_wypozyczalnia(wypozyczalnia)
{
    m_wypozyczalnia.m_trwaOperacja = true;
    m_wypozyczalnia.m_opisOperacji = opis;
    m_wypozyczalnia.m_kroki.clear();
    m_wypozyczalnia.m_platnosciPrzed = m_wypozyczalnia.m_platnosci.size();
}

Wypozyczalnia::Operacja::~Operacja()
{
    m_wypozyczalnia.m_trwaOperacja = false;
    m_wypozyczalnia.m_platnosciPo = m_wypozyczalnia.m_platnosci.size();
    m_wypozyczalnia.m_zostaloPo.clear();
    for (const Krok& krok : m_wypozyczalnia.m_kroki) {
        const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(krok.idWypozyczenia);
        m_wypozyczalnia.m_zostaloPo[krok.idWypozyczenia] = w->liczbaNiezwroconych();
    }
}

void Wypozyczalnia::zapamietaj(Krok krok)
{
    if (m_trwaOperacja) m_kroki.push_back(std::move(krok));
}

QString Wypozyczalnia::doCofniecia() const
{
    return m_kroki.empty() ? QString() : m_opisOperacji;
}

double Wypozyczalnia::pieniadzeDoCofniecia() const
{
    double suma = 0.0;
    if (!m_kroki.empty()) {
        for (std::size_t i = m_platnosciPrzed; i < m_platnosciPo; ++i) suma += m_platnosci[i].kwota;
    }
    return suma;
}

bool Wypozyczalnia::cofnij(QString* blad)
{
    if (m_kroki.empty()) {
        if (blad) *blad = "nie ma czego cofnąć";
        return false;
    }
    // Ktoś mógł w międzyczasie zmienić to samo, np. sprzęt poszedł już do następnego klienta
    for (const Krok& krok : m_kroki) {
        const Wypozyczenie* w = znajdzWypozyczenie(krok.idWypozyczenia);
        bool aktualne = w && w->liczbaNiezwroconych() == m_zostaloPo.value(krok.idWypozyczenia);
        for (const Krok::Sztuka& s : krok.sprzet) {
            const Sprzet* sztuka = znajdzSprzet(s.uid);
            aktualne = aktualne && sztuka && sztuka->stan() == s.po;
        }
        if (!aktualne) {
            if (blad) *blad = "wypożyczenie " + krok.idWypozyczenia + " albo jego sprzęt zmieniono już później";
            return false;
        }
    }

    const std::vector<Wypozyczenie> poprzednieWypozyczenia = m_wypozyczenia;
    const std::vector<Platnosc> poprzedniePlatnosci = m_platnosci;
    for (auto krok = m_kroki.rbegin(); krok != m_kroki.rend(); ++krok) {
        Wypozyczenie& w = *const_cast<Wypozyczenie*>(znajdzWypozyczenie(krok->idWypozyczenia));
        if (krok->przed) {
            w = *krok->przed;
        } else {
            w.oznaczCofniete(m_zegar.dzis());   // numer umowy nie może się powtórzyć, więc wpis zostaje
        }
        for (const Krok::Sztuka& s : krok->sprzet) {
            sprzetDoZmiany(s.uid)->ustawStan(s.przed);
            sprzetDoZmiany(s.uid)->ustawLokalizacje(s.lokalizacja);
        }
    }
    m_platnosci.erase(m_platnosci.begin() + std::ptrdiff_t(m_platnosciPrzed), m_platnosci.begin() + std::ptrdiff_t(m_platnosciPo));

    if (!zapiszWszystko(blad) || !m_repozytorium.zapiszPlatnosci(m_platnosci, blad)) {
        m_wypozyczenia = poprzednieWypozyczenia;
        m_platnosci = poprzedniePlatnosci;
        for (const Krok& krok : m_kroki) {
            for (const Krok::Sztuka& s : krok.sprzet) {
                sprzetDoZmiany(s.uid)->ustawStan(s.po);
                if (s.po != StanSprzetu::Zgubiony) sprzetDoZmiany(s.uid)->ustawLokalizacje(m_oddzial);
            }
        }
        zapiszWszystko(nullptr);
        m_repozytorium.zapiszPlatnosci(m_platnosci, nullptr);
        return false;
    }
    for (const Krok& krok : m_kroki) {
        QStringList uidy;
        for (const Krok::Sztuka& s : krok.sprzet) uidy << s.uid;
        zglos(uidy.isEmpty() ? "przedluzenie" : "zwrot", uidy.size() == 1 ? uidy.first() : QString(), uidy,
              znajdzWypozyczenie(krok.idWypozyczenia));
    }
    m_kroki.clear();
    return true;
}
