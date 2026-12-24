// Wypozyczalnia – poprawianie i usuwanie danych klientów.
//
// RODO: na prośbę klienta usuwamy jego dane od razu, chyba że rozliczeń trzeba jeszcze pilnować. Bez prośby znikają same
// po LATA_DANYCH od końca roku, w którym skończyło się ostatnie wypożyczenie. Na serwerze robi to samo funkcja porzadki().

#include "logika/wypozyczalnia.h"

#include <algorithm>

#include <QRegularExpression>

#include "dane/repozytorium.h"
#include "logika/zegar.h"

namespace {

const QDate BEZ_KONCA(9999, 12, 31);   // niezwrócony sprzęt

}  // namespace

// ------------------------------------------------------------------ klient

bool Wypozyczalnia::sprawdzKlienta(QString& imie, QString& nazwisko, QString& telefon, QString* blad)
{
    for (QString* pole : {&imie, &nazwisko, &telefon}) {
        *pole = pole->replace(';', ' ').simplified();   // średnik rozdziela pola w pliku
    }
    if (imie.isEmpty() || nazwisko.isEmpty()) {
        if (blad) *blad = "podaj imię i nazwisko";
        return false;
    }
    static const QRegularExpression wzorTelefonu("^\\+?[0-9 -]{9,}$");
    if (!telefon.isEmpty() && !wzorTelefonu.match(telefon).hasMatch()) {
        if (blad) *blad = "niepoprawny numer telefonu „" + telefon + "”";
        return false;
    }
    return true;
}

bool Wypozyczalnia::zapiszKlientow(std::vector<Klient> poprzedni, QString* blad)
{
    if (m_repozytorium.zapiszKlientow(m_klienci, blad)) {
        return true;
    }
    m_klienci = std::move(poprzedni);
    return false;
}

bool Wypozyczalnia::zmienKlienta(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon,
                                 QString* blad)
{
    Klient* klient = const_cast<Klient*>(znajdzKlienta(id));
    if (!klient) {
        if (blad) *blad = "nieznany klient " + id;
        return false;
    }
    QString i = imie;
    QString n = nazwisko;
    QString t = telefon;
    if (!sprawdzKlienta(i, n, t, blad)) {
        return false;
    }
    const std::vector<Klient> poprzedni = m_klienci;
    klient->ustawImie(i);
    klient->ustawNazwisko(n);
    klient->ustawTelefon(t);
    return zapiszKlientow(poprzedni, blad);
}

// ------------------------------------------------------------------ usuwanie danych

QMap<QString, QDate> Wypozyczalnia::terminyDanych() const
{
    QMap<QString, QDate> terminy;
    for (const Wypozyczenie& w : m_wypozyczenia) {
        const QDate termin = w.otwarte() ? BEZ_KONCA : QDate(w.koniec().year() + LATA_DANYCH, 12, 31);
        QDate& najpozniejszy = terminy[w.idKlienta()];
        najpozniejszy = std::max(najpozniejszy, termin);
    }
    return terminy;
}

const Klient* Wypozyczalnia::klientDoUsuniecia(const QString& id, QString* blad) const
{
    const Klient* klient = znajdzKlienta(id);
    if (!klient) {
        if (blad) *blad = "nieznany klient " + id;
        return nullptr;
    }
    const QDate termin = terminyDanych().value(klient->id());
    if (termin == BEZ_KONCA) {
        if (blad) *blad = "klient ma niezwrócony sprzęt";
        return nullptr;
    }
    if (termin >= m_zegar.dzis()) {
        if (blad) {
            *blad = "rozliczenia wypożyczeń trzeba trzymać do " + termin.toString("dd.MM.yyyy")
                    + ", potem program sam usunie dane tego klienta";
        }
        return nullptr;
    }
    return klient;
}

bool Wypozyczalnia::usunKlienta(const QString& id, QString* blad)
{
    const Klient* klient = klientDoUsuniecia(id, blad);
    if (!klient) {
        return false;
    }
    const std::vector<Klient> poprzedni = m_klienci;
    const auto miejsce = m_klienci.begin() + (klient - m_klienci.data());
    if (terminyDanych().contains(klient->id())) {
        miejsce->usunDane();   // stare wypożyczenia muszą na coś wskazywać
    } else {
        m_klienci.erase(miejsce);
    }
    return zapiszKlientow(poprzedni, blad);
}

int Wypozyczalnia::usunStareDane(QString* blad)
{
    // Komputer z datą przestawioną w przyszłość skasowałby dane za wcześnie, a tego nie da się cofnąć.
    // Działająca wypożyczalnia ma jakieś wypożyczenie z ostatniego roku.
    const QDate dzis = m_zegar.dzis();
    const auto zOstatniegoRoku = [&dzis](const Wypozyczenie& w) { return w.dataOd() > dzis.addYears(-1); };
    if (std::none_of(m_wypozyczenia.begin(), m_wypozyczenia.end(), zOstatniegoRoku)) {
        return 0;
    }

    const std::vector<Klient> poprzedni = m_klienci;
    const QMap<QString, QDate> terminy = terminyDanych();
    int ile = 0;
    for (Klient& klient : m_klienci) {
        const QDate termin = terminy.value(klient.id());
        if (termin.isValid() && termin < dzis && !klient.usuniety()) {
            klient.usunDane();
            ++ile;
        }
    }
    return ile > 0 && zapiszKlientow(poprzedni, blad) ? ile : 0;
}
