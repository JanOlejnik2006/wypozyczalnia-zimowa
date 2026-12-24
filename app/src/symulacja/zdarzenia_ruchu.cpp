#include "symulacja/zdarzenia_ruchu.h"

#include <algorithm>

#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "symulacja/dane_pokazu.h"

namespace {

QString zl(double kwota)
{
    return QString::number(kwota, 'f', 2) + QChar(QChar::Nbsp) + "zł";   // kwota nie łamie się w panelu
}

// Równowaga przy ZAJETE. O każdy procent mniej u klientów tyle samo częściej ktoś wypożycza i rzadziej oddaje.
int wagaRuchu(double odchylenie)
{
    return std::clamp(int(45 + 600 * odchylenie), 5, 90);
}

template <class T>
const T& losowy(const std::vector<T>& lista, QRandomGenerator& los)
{
    return lista[los.bounded(quint32(lista.size()))];
}

QString lista(const QStringList& nazwy)
{
    return nazwy.size() <= 4 ? nazwy.join(", ") : nazwy.mid(0, 3).join(", ") + QString(" i jeszcze %1").arg(nazwy.size() - 3);
}

QString poTerminie(int dni, int godziny)
{
    if (dni == 1) return "1 dzień po terminie";
    if (dni > 0) return QString("%1 dni po terminie").arg(dni);
    return QString("%1 godz. po terminie").arg(godziny);
}

}  // namespace

ZdarzenieRuchu::ZdarzenieRuchu(Wypozyczalnia& wypozyczalnia, DanePokazu& dane)
    : m_wypozyczalnia(wypozyczalnia), m_dane(dane)
{
}

QString ZdarzenieRuchu::nazwaKlienta(const QString& idKlienta) const
{
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(idKlienta);
    return klient ? klient->pelneNazwisko() : idKlienta;
}

// ------------------------------------------------------------------ NoweWypozyczenie

int NoweWypozyczenie::waga(double zajete) const
{
    return wagaRuchu(DanePokazu::ZAJETE - zajete);
}

QString NoweWypozyczenie::klient()
{
    // Częściej ktoś, kto już u nas był i nic teraz nie ma
    if (m_dane.los().bounded(100) < 60) {
        QSet<QString> zajeci;
        for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) zajeci.insert(w->idKlienta());
        std::vector<QString> wolni;
        for (const Klient& klient : m_wypozyczalnia.klienci()) {
            if (m_dane.nalezy(klient.id()) && !klient.usuniety() && !zajeci.contains(klient.id())) wolni.push_back(klient.id());
        }
        if (!wolni.empty()) return losowy(wolni, m_dane.los());
    }
    const DanePokazu::Osoba osoba = m_dane.osoba();
    QString id;
    if (m_wypozyczalnia.dodajKlienta(osoba.imie, osoba.nazwisko, osoba.telefon, &id)) m_dane.dopisz(id);
    return id;
}

bool NoweWypozyczenie::wykonaj(Wpis& wpis)
{
    DanePokazu::Wolne wolne = m_dane.wolne(m_wypozyczalnia);
    const QStringList uidy = m_dane.dobierz(wolne);
    if (uidy.isEmpty()) {
        return false;
    }
    const DanePokazu::Okres na = m_dane.okres(m_wypozyczalnia, m_wypozyczalnia.zegar().dzis());
    QString id;
    if (!m_wypozyczalnia.wypozycz(klient(), uidy, na.ile, &id, nullptr, na.taryfa)) {
        return false;
    }
    m_dane.dopisz(id);

    const Wypozyczenie& w = *m_wypozyczalnia.znajdzWypozyczenie(id);
    QStringList nazwy;
    for (const QString& uid : uidy) nazwy << m_wypozyczalnia.znajdzSprzet(uid)->nazwa();
    wpis.rodzaj = Wpis::Rodzaj::Wypozyczenie;
    wpis.tytul = QString("Wypożyczenie, %1 szt.").arg(uidy.size());
    wpis.opis = QString("%1, %2, %3").arg(nazwaKlienta(w.idKlienta()), w.opisOkresu(), zl(w.sumaCen()));
    wpis.sprzet = lista(nazwy);
    return true;
}

// ------------------------------------------------------------------ ZwrotSprzetu

int ZwrotSprzetu::waga(double zajete) const
{
    return wagaRuchu(zajete - DanePokazu::ZAJETE);
}

QString ZwrotSprzetu::ktoOddaje()
{
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    std::vector<QString> naDzis, spoznieni, pozostali;
    for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) {
        if (!m_dane.nalezy(w->id())) continue;
        (w->dataDo() == dzis ? naDzis : w->dataDo() < dzis ? spoznieni : pozostali).push_back(w->id());
    }
    const int los = m_dane.los().bounded(100);
    for (const std::vector<QString>* lista : {los < 75 ? &naDzis : los < 90 ? &spoznieni : &pozostali,
                                              &naDzis, &spoznieni, &pozostali}) {
        if (lista->empty()) continue;
        // Mniejsza z dwóch liczb: raczej ktoś, kto wziął sprzęt dawno, a nie przed chwilą
        const quint32 ilu = quint32(lista->size());
        return (*lista)[std::min(m_dane.los().bounded(ilu), m_dane.los().bounded(ilu))];
    }
    return {};
}

bool ZwrotSprzetu::wykonaj(Wpis& wpis)
{
    const QString id = ktoOddaje();
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(id);
    if (!w) {
        return false;
    }
    QStringList uidy;
    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (!p.zwrocona()) uidy << p.uid();
    }
    const int bylo = int(uidy.size());
    if (bylo > 2 && m_dane.los().bounded(100) < 10) uidy = uidy.mid(0, bylo / 2);   // resztę przyniesie później

    double oplaty = 0.0;
    bool uszkodzenie = false;
    Wypozyczalnia::WynikZwrotu wynik;   // spóźnienie jest to samo dla każdej sztuki
    QStringList nazwy;
    for (const QString& uid : uidy) {
        const bool uszkodzona = m_dane.los().bounded(100) < 2;
        if (!m_wypozyczalnia.zwroc(uid, uszkodzona, &wynik)) {
            return false;
        }
        oplaty += wynik.kara;
        uszkodzenie = uszkodzenie || uszkodzona;
        nazwy << m_wypozyczalnia.znajdzSprzet(uid)->nazwa() + (uszkodzona ? " (uszkodzone)" : "");
    }

    const bool spoznienie = wynik.karaSpoznienie > 0;
    wpis.rodzaj = oplaty > 0 ? Wpis::Rodzaj::Oplata : Wpis::Rodzaj::Zwrot;
    wpis.tytul = QString(spoznienie ? "Zwrot po terminie, " : uszkodzenie ? "Zwrot z uszkodzeniem, " : "Zwrot, ")
                 + (int(uidy.size()) < bylo ? QString("%1 z %2 szt.").arg(uidy.size()).arg(bylo) : QString("%1 szt.").arg(bylo));
    wpis.opis = nazwaKlienta(w->idKlienta())
                + (spoznienie ? ", " + poTerminie(wynik.dniSpoznienia, wynik.godzinySpoznienia) : QString())
                + (oplaty > 0 ? ", opłata " + zl(oplaty) : ", bez opłat");
    wpis.sprzet = lista(nazwy);
    return true;
}

// ------------------------------------------------------------------ PrzedluzenieWypozyczenia

int PrzedluzenieWypozyczenia::waga(double) const
{
    return 6;
}

bool PrzedluzenieWypozyczenia::wykonaj(Wpis& wpis)
{
    std::vector<QString> chetni;
    for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) {
        if (m_dane.nalezy(w->id()) && w->godziny() == 0 && w->dataDo() >= m_wypozyczalnia.zegar().dzis()) chetni.push_back(w->id());
    }
    if (chetni.empty()) {
        return false;
    }
    const QString id = losowy(chetni, m_dane.los());
    double doplata = 0.0;
    if (!m_wypozyczalnia.przedluz(id, 1 + m_dane.los().bounded(2), &doplata)) {
        return false;
    }
    const Wypozyczenie& w = *m_wypozyczalnia.znajdzWypozyczenie(id);
    wpis.tytul = "Przedłużenie do " + w.dataDo().toString("dd.MM.yyyy");
    wpis.opis = nazwaKlienta(w.idKlienta()) + ", dopłata " + zl(doplata);
    return true;
}

// ------------------------------------------------------------------ NaprawaSprzetu

int NaprawaSprzetu::waga(double) const
{
    return 4;
}

bool NaprawaSprzetu::wykonaj(Wpis& wpis)
{
    std::vector<const Sprzet*> czeka;
    for (const std::unique_ptr<Sprzet>& sztuka : m_wypozyczalnia.sprzet()) {
        const bool doNaprawy = sztuka->stan() == StanSprzetu::Uszkodzony || sztuka->stan() == StanSprzetu::WSerwisie;
        if (doNaprawy && m_dane.nalezy(sztuka->uid())) czeka.push_back(sztuka.get());
    }
    if (czeka.empty()) {
        return false;
    }
    const Sprzet& sztuka = *losowy(czeka, m_dane.los());
    const bool gotowa = sztuka.stan() == StanSprzetu::WSerwisie;
    if (!m_wypozyczalnia.zmienStan(sztuka.uid(), gotowa ? StanSprzetu::Dostepny : StanSprzetu::WSerwisie)) {
        return false;
    }
    wpis.tytul = gotowa ? "Po naprawie znowu dostępne" : "Do serwisu";
    wpis.opis = sztuka.nazwa();
    return true;
}
