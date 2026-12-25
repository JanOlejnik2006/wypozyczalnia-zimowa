#include "rezerwacje.h"

#include <QLocale>

#include "baza.h"
#include "poczta.h"

Rezerwacje::Rezerwacje(Baza& baza, Stany& stany, Konta& konta, Poczta& poczta, QObject* rodzic)
    : QObject(rodzic)
    , m_baza(baza)
    , m_stany(stany)
    , m_konta(konta)
    , m_poczta(poczta)
{
}

bool Rezerwacje::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    const bool nowa = zapytanie.sciezka == "/api/rezerwacje";
    if (zapytanie.metoda != "POST" || (!nowa && zapytanie.sciezka != "/api/rezerwacje/anuluj")) {
        return false;
    }
    const Konta::Sesja sesja = m_konta.zalogowany(zapytanie);
    if (sesja.idKonta.isEmpty()) {
        odpowiedz(Odpowiedz::blad(401, "Najpierw się zaloguj."));
        return true;
    }
    if (!nowa) {
        anuluj(sesja, zapytanie.json()["id"].toString(), odpowiedz);
        return true;
    }
    Stany::Koszyk koszyk;
    if (!Stany::Koszyk::zJson(zapytanie.json(), koszyk)) {
        odpowiedz(Odpowiedz::blad(400, "Wybierz sprzęt i termin."));
        return true;
    }
    if (!m_konta.wolnoProbowac("rezerwacja " + sesja.idKonta, 30)) {   // jedna osoba nie zatka kolejki
        odpowiedz(Odpowiedz::blad(429, "Za dużo prób. Spróbuj ponownie za 15 minut."));
        return true;
    }
    m_kolejka.enqueue([this, sesja, koszyk, odpowiedz] { zarezerwuj(sesja, koszyk, odpowiedz); });
    if (!m_zajete) nastepna();
    return true;
}

void Rezerwacje::nastepna()
{
    m_zajete = !m_kolejka.isEmpty();
    if (m_zajete) m_kolejka.dequeue()();
}

void Rezerwacje::zarezerwuj(const Konta::Sesja& sesja, const Stany::Koszyk& koszyk, const Odpowiadanie& odpowiedz)
{
    m_stany.odswiez(true, [this, sesja, koszyk, odpowiedz](bool swieze) {
        QString przeszkoda = swieze ? m_stany.przeszkoda(koszyk) : "Baza chwilowo nie odpowiada. Spróbuj za kilka minut.";
        if (przeszkoda.isEmpty() && m_stany.aktywneRezerwacje(sesja.idKonta) >= Stany::MAKS_REZERWACJI) {
            przeszkoda = QString("Masz już %1 rezerwacje. Odbierz albo anuluj jedną z nich.").arg(Stany::MAKS_REZERWACJI);
        }
        if (!przeszkoda.isEmpty()) {
            odpowiedz(Odpowiedz::blad(swieze ? 409 : 503, przeszkoda));
            nastepna();
            return;
        }
        const Stany::Wycena wycena = m_stany.wycen(koszyk);
        QJsonObject wiersz{
            {"konto", sesja.idKonta},
            {"oddzial", koszyk.oddzial},
            {"data_od", koszyk.od.toString(Qt::ISODate)},
            {"data_do", koszyk.zwrot().toString(Qt::ISODate)},
            {"pozycje", Rezerwacja::pozycjeNaJson(koszyk.pozycje)},
            {"taryfa", wycena.taryfa},
            {"cena", wycena.cena},
            {"kaucja", wycena.kaucja},
        };
        if (koszyk.godzina.isValid()) wiersz["godzina"] = koszyk.godzina.toString("HH:mm");
        m_baza.dodaj("rezerwacje", wiersz, [this, sesja, koszyk, wycena, odpowiedz](const Baza::Wynik& wynik) {
            if (wynik.ok && !wynik.wiersze.isEmpty()) {
                const QString id = wynik.wiersze.first()["id"].toString();
                odpowiedz(Odpowiedz::json({{"id", id}}));
                // Kto w kółko rezerwuje i anuluje, nie zapcha skrzynki, z której idą wiadomości
                if (m_konta.wolnoProbowac("potwierdzenie rezerwacji " + sesja.idKonta, 10, 24 * 3600)) potwierdz(sesja.email, id, koszyk, wycena);
                m_stany.odswiez(true, [](bool) {});   // strona od razu pokaże mniej wolnych
            } else {
                odpowiedz(Odpowiedz::blad(503, "Nie udało się zapisać rezerwacji. Spróbuj za kilka minut."));
            }
            nastepna();
        });
    });
}

void Rezerwacje::anuluj(const Konta::Sesja& sesja, const QString& id, const Odpowiadanie& odpowiedz)
{
    // Tylko własna i jeszcze nieodebrana
    m_baza.zmien("rezerwacje?id=eq." + Baza::zakodowany(id) + "&konto=eq." + sesja.idKonta + "&status=eq.nowa",
                 {{"status", "anulowana"}}, [this, odpowiedz](const Baza::Wynik& wynik) {
        if (!wynik.ok) {
            odpowiedz(Odpowiedz::blad(503, "Nie udało się anulować rezerwacji. Spróbuj za kilka minut."));
        } else if (wynik.wiersze.isEmpty()) {
            odpowiedz(Odpowiedz::blad(404, "Tej rezerwacji nie można już anulować."));
        } else {
            odpowiedz(Odpowiedz::json({{"anulowano", true}}));
            m_stany.odswiez(true, [](bool) {});
        }
    });
}

void Rezerwacje::potwierdz(const QString& email, const QString& id, const Stany::Koszyk& koszyk, const Stany::Wycena& wycena)
{
    const QLocale polski(QLocale::Polish);
    const auto dzien = [&](const QDate& data) { return polski.toString(data, "dddd, d MMMM yyyy"); };
    const auto zl = [&](double kwota) { return polski.toString(kwota, 'f', 2) + " zł"; };
    const QJsonObject oddzial = m_stany.opisOddzialu(koszyk.oddzial);
    QString rzeczy;
    for (const Rezerwacja::Pozycja& p : koszyk.pozycje) rzeczy += "- " + p.opis() + "\n";
    m_poczta.wyslij(email, "Rezerwacja " + id,
                    "Dzień dobry,\n\nsprzęt czeka na Ciebie. Numer rezerwacji: " + id + "\n\n" + rzeczy
                        + "\nOddział: " + oddzial["nazwa"].toString() + ", " + oddzial["adres"].toString()
                        + "\nTelefon: " + oddzial["telefon"].toString() + "\nOdbiór: " + dzien(koszyk.od)
                        + (koszyk.godzina.isValid() ? ", około " + koszyk.godzina.toString("HH:mm") : QString())
                        + "\nZwrot: " + dzien(koszyk.zwrot()) + "\nCena: " + zl(wycena.cena) + ", kaucja: " + zl(wycena.kaucja)
                        + "\n\nRezerwacja jest bezpłatna i do niczego nie zobowiązuje. Umowę podpisujesz i płacisz przy odbiorze,"
                          " weź ze sobą dokument ze zdjęciem. Jeśli zmienisz plany, anuluj rezerwację na swoim koncie."
                          " Nieodebrana wygaśnie po zamknięciu oddziału w dniu odbioru.\n");
}
