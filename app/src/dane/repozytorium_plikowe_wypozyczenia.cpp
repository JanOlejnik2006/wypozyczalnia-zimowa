// RepozytoriumPlikowe – część Mateusza: klienci, pracownicy, wypożyczenia, pozycje.
// Przygotowanie folderu, odczyt/zapis rekordów, sprzęt i cennik: repozytorium_plikowe.cpp (Jan).
//
// Do użycia z tamtego pliku (prywatne pomocnicze klasy):
//   wczytajRekordy(plik, {liczbaPol}, rekordy, blad) – rekordy z numerami linii, bez komentarzy
//   zapiszRekordy(plik, "kolumny;…", rekordy, blad) – zapis całego pliku naraz
//   liczba(tekst, wynik), kwota(wartosc), opisBledu(plik, rekord, opis)
//
// Formaty (daty yyyy-MM-dd, kwoty z kropką):
//   klienci.txt       id;imie;nazwisko;telefon;konto;wzrost;but;din;opiekun
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status;taryfa;godzina_od;godziny;pracownik;uwagi
//   platnosci.txt     czas;wypozyczenie;kwota;forma;opis;pracownik
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara;pracownik;uwagi     data_zwrotu pusta = niezwrócona
//   pracownicy.txt    login;imie;nazwisko;skrot_pin;rola      rola: administrator, kierownik albo puste

#include "dane/repozytorium_plikowe.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace {

const char* PLIK_KLIENTOW = "klienci.txt";
const char* PLIK_PRACOWNIKOW = "pracownicy.txt";
const char* PLIK_WYPOZYCZEN = "wypozyczenia.txt";
const char* PLIK_POZYCJI = "pozycje.txt";
const char* PLIK_PLATNOSCI = "platnosci.txt";
const char* FORMAT_DATY = "yyyy-MM-dd";
const char* FORMAT_GODZINY = "HH:mm";

QString dataNaTekst(const QDate& data)
{
    return data.isValid() ? data.toString(FORMAT_DATY) : QString();
}

QDate dataZTekstu(const QString& tekst)
{
    return QDate::fromString(tekst, FORMAT_DATY);   // nieważna, gdy zły format
}

}  // namespace

// ------------------------------------------------------------------ klienci

bool RepozytoriumPlikowe::wczytajKlientow(std::vector<Klient>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_KLIENTOW, {9, 5, 4}, rekordy, blad)) {
        return false;
    }

    std::vector<Klient> klienci;
    QSet<QString> identyfikatory;
    for (const Rekord& rekord : rekordy) {
        const QString& id = rekord.pola[0];
        if (id.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "brak identyfikatora klienta");
            return false;
        }
        if (identyfikatory.contains(id)) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "klient „" + id + "” występuje drugi raz");
            return false;
        }
        if (rekord.pola[2].isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_KLIENTOW, rekord, "brak nazwiska");
            return false;
        }
        identyfikatory.insert(id);
        klienci.emplace_back(id, rekord.pola[1], rekord.pola[2], rekord.pola[3]);
        klienci.back().ustawKonto(rekord.pola[4]);
        klienci.back().ustawDodatki({rekord.pola[5].toInt(), rekord.pola[6], rekord.pola[7], rekord.pola[8]});
    }

    wynik = std::move(klienci);
    return true;
}

bool RepozytoriumPlikowe::zapiszKlientow(const std::vector<Klient>& klienci, QString* blad)
{
    std::vector<QStringList> rekordy;
    for (const Klient& klient : klienci) {
        rekordy.push_back({klient.id(), klient.imie(), klient.nazwisko(), klient.telefon(), klient.konto(),
                           klient.dodatki().wzrost > 0 ? QString::number(klient.dodatki().wzrost) : QString(),
                           klient.dodatki().but, klient.dodatki().din, klient.dodatki().opiekun});
    }
    return zapiszRekordy(PLIK_KLIENTOW, "id;imie;nazwisko;telefon;konto;wzrost;but;din;opiekun", rekordy, blad);
}

// ------------------------------------------------------------------ pracownicy

bool RepozytoriumPlikowe::wczytajPracownikow(std::vector<Pracownik>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_PRACOWNIKOW, {5, 4}, rekordy, blad)) {
        return false;
    }

    static const QRegularExpression wzorSkrotu("^[0-9a-fA-F]{64}$");
    std::vector<Pracownik> pracownicy;
    QSet<QString> loginy;
    for (const Rekord& rekord : rekordy) {
        const QString& login = rekord.pola[0];
        QString problem;
        if (login.isEmpty())                       problem = "brak loginu";
        else if (loginy.contains(login))           problem = "pracownik „" + login + "” występuje drugi raz";
        else if (rekord.pola[2].isEmpty())         problem = "brak nazwiska";
        else if (!rekord.pola[3].isEmpty() && !wzorSkrotu.match(rekord.pola[3]).hasMatch())
                                                   problem = "niepoprawny skrót PIN-u (SHA-256, 64 znaki)";
        else if (!rekord.pola[4].isEmpty() && rekord.pola[4] != "kierownik" && rekord.pola[4] != "administrator")
                                                   problem = "nieznana rola „" + rekord.pola[4] + "”";
        else if (rekord.pola[3].isEmpty() && !rekord.pola[4].isEmpty())
                                                   problem = rekord.pola[4] + " musi mieć PIN";   // inaczej zalogowałby się na niego każdy
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_PRACOWNIKOW, rekord, problem);
            return false;
        }
        loginy.insert(login);
        pracownicy.emplace_back(login, rekord.pola[1], rekord.pola[2], rekord.pola[3],
                                rekord.pola[4] == "administrator" ? Pracownik::Rola::Administrator
                                : rekord.pola[4] == "kierownik"   ? Pracownik::Rola::Kierownik
                                                                  : Pracownik::Rola::Pracownik);
    }
    if (pracownicy.empty()) {
        if (blad) *blad = "brak pracowników – plik " + sciezka(PLIK_PRACOWNIKOW) + " jest pusty albo go nie ma";
        return false;
    }

    wynik = std::move(pracownicy);
    return true;
}

// ------------------------------------------------------------------ wypożyczenia i pozycje

bool RepozytoriumPlikowe::wczytajWypozyczenia(std::vector<Wypozyczenie>& wynik, QString* blad)
{
    // 1. Wypożyczenia
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_WYPOZYCZEN, {12, 11, 10, 7}, rekordy, blad)) {
        return false;
    }

    std::vector<Wypozyczenie> wypozyczenia;
    QHash<QString, std::size_t> indeksy;   // id wypożyczenia → miejsce w wektorze
    for (const Rekord& rekord : rekordy) {
        const QString& id = rekord.pola[0];
        const QDate od = dataZTekstu(rekord.pola[3]);
        const QDate doDnia = dataZTekstu(rekord.pola[4]);
        double kaucja = 0.0;
        StatusWypozyczenia status = StatusWypozyczenia::Otwarte;

        // Godziny: obie kolumny albo żadna
        const QTime godzinaOd = QTime::fromString(rekord.pola[8], FORMAT_GODZINY);
        bool liczbaGodzin = true;
        const int godziny = rekord.pola[9].isEmpty() ? 0 : rekord.pola[9].toInt(&liczbaGodzin);

        QString problem;
        if (id.isEmpty())                                  problem = "brak identyfikatora wypożyczenia";
        else if (indeksy.contains(id))                     problem = "wypożyczenie „" + id + "” występuje drugi raz";
        else if (rekord.pola[1].isEmpty())                 problem = "brak klienta";
        else if (!od.isValid())                            problem = "niepoprawna data od „" + rekord.pola[3] + "”";
        else if (!doDnia.isValid())                        problem = "niepoprawna data do „" + rekord.pola[4] + "”";
        else if (doDnia < od)                              problem = "data do jest wcześniejsza niż data od";
        else if (!liczba(rekord.pola[5], kaucja) || kaucja < 0)
                                                           problem = "niepoprawna kaucja „" + rekord.pola[5] + "”";
        else if (!statusZTekstu(rekord.pola[6], status))   problem = "nieznany status „" + rekord.pola[6] + "”";
        else if (!liczbaGodzin || godziny < 0)             problem = "niepoprawna liczba godzin „" + rekord.pola[9] + "”";
        else if (godziny > 0 ? !godzinaOd.isValid() : !rekord.pola[8].isEmpty())
                                                           problem = "niepoprawna godzina od „" + rekord.pola[8] + "”";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_WYPOZYCZEN, rekord, problem);
            return false;
        }

        Wypozyczenie wypozyczenie(id, rekord.pola[1], rekord.pola[2], od, doDnia, kaucja);
        wypozyczenie.ustawPracownika(rekord.pola[10]);
        wypozyczenie.ustawUwagi(rekord.pola[11]);
        if (!rekord.pola[7].isEmpty()) {
            wypozyczenie.ustawTaryfe(rekord.pola[7]);   // czy taka jest, sprawdza Wypozyczalnia
        }
        if (godziny > 0) {
            wypozyczenie.ustawGodziny(godzinaOd, godziny);
        }
        if (status == StatusWypozyczenia::Zamkniete) {
            wypozyczenie.zamknij();
        }
        indeksy.insert(id, wypozyczenia.size());
        wypozyczenia.push_back(wypozyczenie);
    }

    // 2. Pozycje – każda należy do wypożyczenia z pliku wyżej
    if (!wczytajRekordy(PLIK_POZYCJI, {7, 6, 5}, rekordy, blad)) {
        return false;
    }
    for (const Rekord& rekord : rekordy) {
        const QString& idWypozyczenia = rekord.pola[0];
        const QString& uid = rekord.pola[1];
        const QDate dataZwrotu = dataZTekstu(rekord.pola[3]);
        double cena = 0.0;
        double kara = 0.0;

        QString problem;
        if (!indeksy.contains(idWypozyczenia))
            problem = "nieznane wypożyczenie „" + idWypozyczenia + "”";
        else if (uid.isEmpty())
            problem = "brak UID sprzętu";
        else if (wypozyczenia[indeksy.value(idWypozyczenia)].pozycja(uid))
            problem = "sprzęt " + uid + " występuje drugi raz w wypożyczeniu " + idWypozyczenia;
        else if (!liczba(rekord.pola[2], cena) || cena < 0)
            problem = "niepoprawna cena „" + rekord.pola[2] + "”";
        else if (!rekord.pola[3].isEmpty() && !dataZwrotu.isValid())
            problem = "niepoprawna data zwrotu „" + rekord.pola[3] + "”";
        else if (!liczba(rekord.pola[4], kara) || kara < 0)
            problem = "niepoprawna kara „" + rekord.pola[4] + "”";
        else if (!dataZwrotu.isValid() && kara > 0)
            problem = "kara przy niezwróconym sprzęcie";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_POZYCJI, rekord, problem);
            return false;
        }

        Wypozyczenie::Pozycja pozycja(uid, cena);
        if (dataZwrotu.isValid()) {
            pozycja.zwroc(dataZwrotu, kara, rekord.pola[5], rekord.pola[6]);
        }
        wypozyczenia[indeksy.value(idWypozyczenia)].dodajPozycje(pozycja);
    }

    wynik = std::move(wypozyczenia);
    return true;
}

bool RepozytoriumPlikowe::zapiszWypozyczenia(const std::vector<Wypozyczenie>& wypozyczenia, QString* blad)
{
    std::vector<QStringList> naglowki;
    std::vector<QStringList> pozycje;
    for (const Wypozyczenie& w : wypozyczenia) {
        naglowki.push_back({w.id(), w.idKlienta(), w.oddzial(), dataNaTekst(w.dataOd()), dataNaTekst(w.dataDo()),
                            kwota(w.kaucja()), statusNaTekst(w.status()), w.taryfa(),
                            w.godziny() > 0 ? w.godzinaOd().toString(FORMAT_GODZINY) : QString(),
                            w.godziny() > 0 ? QString::number(w.godziny()) : QString(), w.pracownik(), w.uwagi()});
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            pozycje.push_back({w.id(), p.uid(), kwota(p.cena()), dataNaTekst(p.dataZwrotu()), kwota(p.kara()),
                               p.pracownikZwrotu(), p.uwagi()});
        }
    }

    // Najpierw wypożyczenia, potem pozycje: gdyby drugi zapis się nie udał, pliki dalej dadzą się
    // wczytać (pozycja bez wypożyczenia byłaby błędem odczytu, wypożyczenie bez pozycji nie jest).
    return zapiszRekordy(PLIK_WYPOZYCZEN, "id;klient;oddzial;od;do;kaucja;status;taryfa;godzina_od;godziny;pracownik;uwagi",
                         naglowki, blad)
        && zapiszRekordy(PLIK_POZYCJI, "wypozyczenie;uid;cena;data_zwrotu;kara;pracownik;uwagi", pozycje, blad);
}

// ------------------------------------------------------------------ płatności

bool RepozytoriumPlikowe::wczytajPlatnosci(std::vector<Platnosc>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_PLATNOSCI, {6}, rekordy, blad)) {
        return false;
    }
    std::vector<Platnosc> platnosci;
    for (const Rekord& rekord : rekordy) {
        Platnosc p;
        p.czas = QDateTime::fromString(rekord.pola[0], Qt::ISODate);
        p.wypozyczenie = rekord.pola[1];
        p.forma = rekord.pola[3] == formaNaTekst(FormaPlatnosci::Karta) ? FormaPlatnosci::Karta : FormaPlatnosci::Gotowka;
        p.opis = rekord.pola[4];
        p.pracownik = rekord.pola[5];
        QString problem;
        if (!p.czas.isValid())                             problem = "niepoprawny czas „" + rekord.pola[0] + "”";
        else if (!liczba(rekord.pola[2], p.kwota))         problem = "niepoprawna kwota „" + rekord.pola[2] + "”";
        else if (rekord.pola[3] != formaNaTekst(p.forma))  problem = "nieznana forma płatności „" + rekord.pola[3] + "”";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_PLATNOSCI, rekord, problem);
            return false;
        }
        platnosci.push_back(p);
    }
    wynik = std::move(platnosci);
    return true;
}

bool RepozytoriumPlikowe::zapiszPlatnosci(const std::vector<Platnosc>& platnosci, QString* blad)
{
    std::vector<QStringList> rekordy;
    for (const Platnosc& p : platnosci) {
        rekordy.push_back({p.czas.toString(Qt::ISODate), p.wypozyczenie, kwota(p.kwota), formaNaTekst(p.forma), p.opis, p.pracownik});
    }
    return zapiszRekordy(PLIK_PLATNOSCI, "czas;wypozyczenie;kwota;forma;opis;pracownik", rekordy, blad);
}
