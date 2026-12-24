#include "symulacja/dane_pokazu.h"

#include <algorithm>
#include <cmath>

#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

using Grupa = DanePokazu::Grupa;

constexpr int DNI_HISTORII = 28;
constexpr int DNI_ROZRUCHU = 7;   // na początku historii magazyn zapełnia się stopniowo

const QStringList KASKI = {"XS", "S", "M", "L", "XL"};

struct Model {
    Grupa grupa;
    QString typ;
    QStringList nazwy;
    int ile;
    int najmniejszy;
    int najwiekszy;
    int krok;
};

// Cały magazyn pokazu: 1000 sztuk
const std::vector<Model>& modele()
{
    static const std::vector<Model> lista = {
        {Grupa::Narty, "narty",
         {"Narty allmountain", "Narty carving", "Narty slalom", "Narty freeride", "Narty touringowe"}, 160, 150, 185, 5},
        {Grupa::Deska, "snowboard", {"Snowboard allmountain", "Snowboard park", "Snowboard freeride"}, 70, 144, 165, 3},
        {Grupa::ButyNarciarskie, "buty", {"Buty narciarskie"}, 170, 36, 47, 1},
        {Grupa::ButySnowboardowe, "buty", {"Buty snowboardowe"}, 70, 36, 47, 1},
        {Grupa::Kask, "kask", {"Kask"}, 150, 1, 4, 1},
        {Grupa::Kijki, "kijki", {"Kijki"}, 130, 105, 135, 5},
        {Grupa::NartyDzieci, "narty", {"Narty junior"}, 75, 80, 140, 10},
        {Grupa::ButyDzieci, "buty", {"Buty narciarskie junior"}, 75, 28, 35, 1},
        {Grupa::KaskDzieci, "kask", {"Kask junior"}, 60, 0, 1, 1},
        {Grupa::KijkiDzieci, "kijki", {"Kijki junior"}, 40, 70, 105, 5},
    };
    return lista;
}

QString cechySztuki(const QString& typ, int rozmiar)
{
    if (typ == "narty") return QString("dlugosc=%1,din=%2").arg(rozmiar).arg(std::max(1, (rozmiar - 130) / 5));
    if (typ == "buty") return QString("rozmiar=%1").arg(rozmiar);
    if (typ == "kask") return "rozmiar=" + KASKI[rozmiar];
    return QString("dlugosc=%1").arg(rozmiar);
}

// Jaki rozmiar pasuje na osobę tego wzrostu (cm)
int rozmiarNaWzrost(Grupa grupa, int wzrost)
{
    switch (grupa) {
    case Grupa::Narty: return wzrost - 8;
    case Grupa::Deska: return wzrost - 20;
    case Grupa::ButyNarciarskie:
    case Grupa::ButySnowboardowe: return 36 + (wzrost - 155) * 2 / 7;
    case Grupa::Kask: return 1 + (wzrost - 155) / 12;
    case Grupa::NartyDzieci: return wzrost - 10;
    case Grupa::ButyDzieci: return 28 + (wzrost - 105) / 6;
    case Grupa::KaskDzieci: return wzrost > 125 ? 1 : 0;
    case Grupa::Kijki:
    case Grupa::KijkiDzieci: return wzrost * 7 / 10;
    }
    return 0;
}

int najwyzszyNumer(int dotad, const QString& numer)
{
    return std::max(dotad, numer.toInt());   // nie liczba = 0
}

}  // namespace

DanePokazu::DanePokazu(const Wypozyczalnia& wypozyczalnia, const QStringList& pracownicy, quint32 ziarno)
    : m_los(ziarno)
{
    wymyslSprzet(wypozyczalnia);
    wymyslWypozyczenia(wypozyczalnia, pracownicy);
}

const std::vector<std::unique_ptr<Sprzet>>& DanePokazu::sprzet() const
{
    return m_sprzet;
}

const std::vector<Klient>& DanePokazu::klienci() const
{
    return m_klienci;
}

const std::vector<Wypozyczenie>& DanePokazu::wypozyczenia() const
{
    return m_wypozyczenia;
}

bool DanePokazu::nalezy(const QString& id) const
{
    return m_sztuki.contains(id) || m_dopisane.contains(id);
}

void DanePokazu::dopisz(const QString& id)
{
    m_dopisane.insert(id);
}

QRandomGenerator& DanePokazu::los()
{
    return m_los;
}

// ------------------------------------------------------------------ magazyn

void DanePokazu::wymyslSprzet(const Wypozyczalnia& wypozyczalnia)
{
    for (const Model& model : modele()) {
        if (!wypozyczalnia.cennik().zawiera(model.typ)) {
            continue;
        }
        const int rozmiarow = (model.najwiekszy - model.najmniejszy) / model.krok + 1;
        for (int i = 0; i < model.ile; ++i) {
            // Średnia z dwóch losowań: środkowych rozmiarów jest najwięcej, jak w prawdziwej wypożyczalni
            const int ktory = (m_los.bounded(rozmiarow) + m_los.bounded(rozmiarow)) / 2;
            const int rozmiar = model.najmniejszy + ktory * model.krok;
            QString uid;
            do {
                uid = QString("%1").arg(m_los.generate(), 8, 16, QChar('0')).toUpper();   // jak naklejka z 4 bajtami
            } while (m_sztuki.contains(uid) || wypozyczalnia.znajdzSprzet(uid));

            const QString nazwa = model.nazwy[m_los.bounded(int(model.nazwy.size()))];
            std::unique_ptr<Sprzet> sztuka =
                Sprzet::utworz(model.typ, uid, nazwa + " " + (model.typ == "kask" ? KASKI[rozmiar] : QString::number(rozmiar)));
            sztuka->ustawCechy(cechySztuki(model.typ, rozmiar));
            sztuka->ustawOddzial(wypozyczalnia.oddzial());
            sztuka->ustawLokalizacje(wypozyczalnia.oddzial());
            if (m_los.bounded(100) < 2) {
                sztuka->ustawStan(m_los.bounded(2) ? StanSprzetu::WSerwisie : StanSprzetu::Uszkodzony);
            }
            m_sztuki.insert(uid, {model.grupa, rozmiar});
            m_sprzet.push_back(std::move(sztuka));
        }
    }
}

DanePokazu::Wolne DanePokazu::wolne(const Wypozyczalnia& wypozyczalnia) const
{
    Wolne wynik;
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        const auto nasza = m_sztuki.constFind(sztuka->uid());
        if (nasza != m_sztuki.constEnd() && sztuka->dostepny() && sztuka->lokalizacja() == wypozyczalnia.oddzial()) {
            wynik[nasza->grupa].append(sztuka->uid());
        }
    }
    return wynik;
}

double DanePokazu::zajete(const Wypozyczalnia& wypozyczalnia) const
{
    int sprawnych = 0;
    int uKlientow = 0;
    for (const std::unique_ptr<Sprzet>& sztuka : wypozyczalnia.sprzet()) {
        if (!m_sztuki.contains(sztuka->uid())) continue;
        const bool wypozyczona = sztuka->stan() == StanSprzetu::Wypozyczony;
        if (wypozyczona) ++uKlientow;
        if (wypozyczona || sztuka->dostepny()) ++sprawnych;
    }
    return sprawnych ? double(uKlientow) / sprawnych : 0.0;
}

// ------------------------------------------------------------------ klienci

DanePokazu::Osoba DanePokazu::osoba()
{
    static const QStringList KOBIETY = {
        "Anna", "Maria", "Katarzyna", "Małgorzata", "Agnieszka", "Barbara", "Ewa", "Magdalena", "Joanna", "Monika",
        "Zofia", "Julia", "Natalia", "Karolina", "Aleksandra", "Paulina", "Marta", "Weronika", "Alicja", "Dorota",
    };
    static const QStringList MEZCZYZNI = {
        "Piotr", "Krzysztof", "Andrzej", "Tomasz", "Paweł", "Stanisław", "Michał", "Marcin", "Jakub", "Adam",
        "Łukasz", "Grzegorz", "Filip", "Wojciech", "Mariusz", "Dariusz", "Kamil", "Rafał", "Bartosz", "Szymon",
    };
    static const QStringList NAZWISKA = {
        "Nowak", "Kowalski", "Wiśniewski", "Wójcik", "Kowalczyk", "Kamiński", "Lewandowski", "Zieliński", "Szymański",
        "Woźniak", "Dąbrowski", "Kozłowski", "Jankowski", "Wojciechowski", "Kwiatkowski", "Krawczyk", "Kaczmarek",
        "Piotrowski", "Grabowski", "Zając", "Pawłowski", "Michalski", "Król", "Wieczorek", "Jabłoński", "Wróbel",
        "Majewski", "Stępień", "Malinowski", "Jaworski", "Adamczyk", "Dudek", "Pawlak", "Górski", "Nowicki", "Sikora",
        "Walczak", "Witkowski", "Baran", "Rutkowski", "Michalak", "Szewczyk", "Ostrowski", "Tomaszewski", "Pietrzak",
        "Zalewski", "Wróblewski", "Marciniak", "Jasiński", "Sadowski", "Bąk", "Zawadzki", "Jakubowski", "Wilk",
        "Chmielewski", "Borkowski", "Włodarczyk", "Sokołowski", "Szczepański", "Sawicki",
    };
    const bool kobieta = m_los.bounded(2);
    const QStringList& imiona = kobieta ? KOBIETY : MEZCZYZNI;
    Osoba osoba;
    osoba.imie = imiona[m_los.bounded(int(imiona.size()))];
    osoba.nazwisko = NAZWISKA[m_los.bounded(int(NAZWISKA.size()))];
    if (kobieta && osoba.nazwisko.endsWith("ki")) {   // Kowalski → Kowalska
        osoba.nazwisko.replace(osoba.nazwisko.size() - 1, 1, "a");
    }
    // Okrągłe numery, jak w danych przykładowych
    osoba.telefon = QString::number(600000000 + m_los.bounded(10) * 1000000 + (1 + m_los.bounded(9)) * 100000
                                    + (1 + m_los.bounded(9)) * 100);
    return osoba;
}

DanePokazu::Okres DanePokazu::okres(const Wypozyczalnia& wypozyczalnia, const QDate& od)
{
    Okres wynik{"dzienna", 1 + m_los.bounded(3)};
    const int los = m_los.bounded(100);
    if (los < 25) {
        wynik = {"godzinowa", 1 + m_los.bounded(4)};
    } else if (los < 40) {
        wynik = {"tygodniowa", 7};
    } else if (od.dayOfWeek() >= 5) {   // piątek, sobota, niedziela
        wynik.taryfa = "weekendowa";
    }
    if (!wypozyczalnia.strategia(wynik.taryfa).dostepna()) {   // w cenniku nie ma takich stawek
        wynik = {"dzienna", 1};
    }
    return wynik;
}

QString DanePokazu::wezNajblizszy(Wolne& wolne, Grupa grupa, int wzrost) const
{
    QStringList& lista = wolne[grupa];
    const int rozmiar = rozmiarNaWzrost(grupa, wzrost);
    const auto roznica = [this, rozmiar](const QString& uid) { return std::abs(m_sztuki.value(uid).rozmiar - rozmiar); };
    const auto najblizszy = std::min_element(lista.begin(), lista.end(), [&roznica](const QString& a, const QString& b) {
        return roznica(a) < roznica(b);
    });
    if (najblizszy == lista.end()) {
        return {};
    }
    const QString uid = *najblizszy;
    lista.erase(najblizszy);
    return uid;
}

QStringList DanePokazu::dobierz(Wolne& wolne)
{
    struct Czesc {
        Grupa grupa;
        int szansa;   // w procentach – część osób ma własne buty albo kask
    };
    static const std::vector<Czesc> NARCIARZ = {
        {Grupa::Narty, 100}, {Grupa::ButyNarciarskie, 90}, {Grupa::Kask, 75}, {Grupa::Kijki, 80}};
    static const std::vector<Czesc> SNOWBOARDZISTA = {
        {Grupa::Deska, 100}, {Grupa::ButySnowboardowe, 90}, {Grupa::Kask, 65}};
    static const std::vector<Czesc> DZIECKO = {
        {Grupa::NartyDzieci, 100}, {Grupa::ButyDzieci, 95}, {Grupa::KaskDzieci, 80}, {Grupa::KijkiDzieci, 50}};

    const int los = m_los.bounded(100);
    const int osob = los < 55 ? 1 : los < 80 ? 2 : los < 92 ? 3 : 4;
    QStringList uidy;
    for (int i = 0; i < osob; ++i) {
        const bool dziecko = i > 0 && m_los.bounded(100) < 65;   // pierwszy jest dorosły – to on wypożycza
        const std::vector<Czesc>& zestaw = dziecko ? DZIECKO : m_los.bounded(100) < 70 ? NARCIARZ : SNOWBOARDZISTA;
        const int wzrost = dziecko ? 105 + m_los.bounded(45) : 155 + m_los.bounded(20) + m_los.bounded(20);
        for (const Czesc& czesc : zestaw) {
            if (m_los.bounded(100) >= czesc.szansa) continue;
            const QString uid = wezNajblizszy(wolne, czesc.grupa, wzrost);
            if (!uid.isEmpty()) {
                uidy.append(uid);
            } else if (czesc.szansa == 100) {
                break;   // bez nart albo deski reszta zestawu się nie przyda
            }
        }
    }
    return uidy;
}

// ------------------------------------------------------------------ historia

void DanePokazu::wymyslWypozyczenia(const Wypozyczalnia& wypozyczalnia, const QStringList& pracownicy)
{
    const QDate dzis = wypozyczalnia.zegar().dzis();
    int numerKlienta = 0;
    for (const Klient& klient : wypozyczalnia.klienci()) {
        numerKlienta = najwyzszyNumer(numerKlienta, klient.id().mid(1));   // "K000012"
    }
    int numerWypozyczenia = 0;
    for (const Wypozyczenie& w : wypozyczalnia.wypozyczenia()) {
        numerWypozyczenia = najwyzszyNumer(numerWypozyczenia, w.id().section('-', -1));   // "ZAKOPANE-000123"
    }

    QHash<QString, Sprzet*> sztuki;
    Wolne wolne;
    int sprawnych = 0;
    for (const std::unique_ptr<Sprzet>& sztuka : m_sprzet) {
        sztuki.insert(sztuka->uid(), sztuka.get());
        if (!sztuka->dostepny()) continue;
        wolne[m_sztuki.value(sztuka->uid()).grupa].append(sztuka->uid());
        ++sprawnych;
    }

    int uKlientow = 0;
    QMultiMap<QDate, size_t> powroty;    // którego dnia klient odda sprzęt → miejsce wypożyczenia na liście
    std::vector<QDate> wolnyOd;          // dla każdego klienta: od kiedy nie ma u siebie sprzętu

    const auto ktos = [this, &pracownicy] {
        return pracownicy.isEmpty() ? QString() : pracownicy[m_los.bounded(int(pracownicy.size()))];
    };
    const auto oddaj = [&](Wypozyczenie& w, const QDate& kiedy) {
        const StrategiaCeny& taryfa = wypozyczalnia.strategia(w.taryfa());
        const QString przyjal = ktos();
        for (Wypozyczenie::Pozycja& p : w.pozycje()) {
            const Sprzet& sztuka = *sztuki.value(p.uid());
            double kara = taryfa.karaZaSpoznienie(sztuka, w.dniSpoznienia(kiedy));
            if (m_los.bounded(100) < 2) kara += taryfa.karaZaUszkodzenie(sztuka);   // od tego czasu już naprawiona
            p.zwroc(kiedy, kara, przyjal);
            wolne[m_sztuki.value(p.uid()).grupa].append(p.uid());
            --uKlientow;
        }
        w.zamknij();
    };

    for (int dzien = 0; dzien <= DNI_HISTORII; ++dzien) {
        const QDate data = dzis.addDays(dzien - DNI_HISTORII);
        for (const size_t ktore : powroty.values(data)) {
            // Większość dzisiejszych zwrotów zostaje na pokaz
            if (data < dzis || m_los.bounded(4) == 0) oddaj(m_wypozyczenia[ktore], data);
        }

        // Dzisiaj trochę więcej niż dotąd, więc dzień zaczyna się od kilku nowych wypożyczeń
        const double zajete = std::min(1.0, double(dzien + 1) / DNI_ROZRUCHU) * (data < dzis ? ZAJETE - 0.05 : ZAJETE);
        while (uKlientow < zajete * sprawnych) {
            const QStringList uidy = dobierz(wolne);
            if (uidy.isEmpty()) break;

            // Klient: co drugi już kiedyś był
            size_t klient = m_klienci.size();
            if (!m_klienci.empty() && m_los.bounded(2)) {
                const size_t stary = m_los.bounded(quint32(m_klienci.size()));
                if (wolnyOd[stary] < data) klient = stary;
            }
            if (klient == m_klienci.size()) {
                const Osoba o = osoba();
                m_klienci.emplace_back(QString("K%1").arg(++numerKlienta, 6, 10, QChar('0')), o.imie, o.nazwisko, o.telefon);
                m_dopisane.insert(m_klienci.back().id());
                wolnyOd.push_back(data);
            }

            Okres na = okres(wypozyczalnia, data);
            if (na.taryfa == "godzinowa" && data == dzis) na = {"dzienna", 1};   // dzisiejsze godzinowe zaczną się na żywo
            const StrategiaCeny& taryfa = wypozyczalnia.strategia(na.taryfa);
            std::vector<const Sprzet*> zestaw;
            for (const QString& uid : uidy) zestaw.push_back(sztuki.value(uid));
            const Wypozyczalnia::Wycena wycena =
                Wypozyczalnia::wycenZestaw(zestaw, wypozyczalnia.cennik(), taryfa, data, na.ile);

            Wypozyczenie nowe(QString("%1-%2").arg(wypozyczalnia.oddzial()).arg(++numerWypozyczenia, 6, 10, QChar('0')),
                              m_klienci[klient].id(), wypozyczalnia.oddzial(), data,
                              taryfa.godzinowa() ? data : data.addDays(na.ile), wycena.kaucja);
            nowe.ustawTaryfe(taryfa.klucz());
            nowe.ustawPracownika(ktos());
            if (taryfa.godzinowa()) nowe.ustawGodziny(QTime(9 + m_los.bounded(7), 15 * m_los.bounded(4)), na.ile);
            for (const QString& uid : uidy) nowe.dodajPozycje(Wypozyczenie::Pozycja(uid, wycena.ceny.value(uid)));
            m_dopisane.insert(nowe.id());
            m_wypozyczenia.push_back(nowe);
            uKlientow += int(uidy.size());

            if (taryfa.godzinowa()) {
                oddaj(m_wypozyczenia.back(), data);
                continue;
            }
            const int spoznienie = m_los.bounded(100) < 15 ? 1 + m_los.bounded(5) : 0;
            const QDate powrot = nowe.dataDo().addDays(spoznienie);
            powroty.insert(powrot, m_wypozyczenia.size() - 1);
            wolnyOd[klient] = powrot;
        }
    }

    for (const Wypozyczenie& w : m_wypozyczenia) {
        if (!w.otwarte()) continue;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) sztuki.value(p.uid())->ustawStan(StanSprzetu::Wypozyczony);
    }
}
