// RepozytoriumPlikowe – pliki zaplecza oraz zapis cennika, pracowników i oddziałów zmienianych w programie.
//
//   odlozone.txt    uid;rezerwacja                                        sztuki odłożone do rezerwacji
//   serwis.txt      data;uid;rodzaj;opis;pracownik                        rodzaj: usterka / naprawa / przeglad
//   zamkniecia.txt  czas;na_start;gotowka;karta;powinno_byc;jest;pracownik   kwoty z platnosci.txt i z przeliczenia kasy
//   notatka.txt     czas;pracownik;tekst                                  jedna linia notatki = jeden wiersz

#include "dane/repozytorium_plikowe.h"

namespace {

struct OpisTabeli {
    const char* plik;
    const char* kolumny;
    int pol;
};

OpisTabeli opisTabeli(Tabela tabela)
{
    switch (tabela) {
    case Tabela::Odlozone: return {"odlozone.txt", "uid;rezerwacja", 2};
    case Tabela::Serwis: return {"serwis.txt", "data;uid;rodzaj;opis;pracownik", 5};
    case Tabela::Zamkniecia: return {"zamkniecia.txt", "czas;na_start;gotowka;karta;powinno_byc;jest;pracownik", 7};
    case Tabela::Notatka: return {"notatka.txt", "czas;pracownik;tekst", 3};
    }
    return {"", "", 0};
}

QString niezerowa(const QString& kwota)
{
    return kwota == "0.00" ? QString() : kwota;   // pusta = nie ma takiej taryfy
}

}  // namespace

bool RepozytoriumPlikowe::wczytajTabele(Tabela tabela, std::vector<QStringList>& wynik, QString* blad)
{
    const OpisTabeli opis = opisTabeli(tabela);
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(opis.plik, {opis.pol}, rekordy, blad)) {
        return false;
    }
    wynik.clear();
    for (const Rekord& rekord : rekordy) wynik.push_back(rekord.pola);
    return true;
}

bool RepozytoriumPlikowe::zapiszTabele(Tabela tabela, const std::vector<QStringList>& wiersze, QString* blad)
{
    const OpisTabeli opis = opisTabeli(tabela);
    return zapiszRekordy(opis.plik, opis.kolumny, wiersze, blad);
}

bool RepozytoriumPlikowe::zapiszCennik(const Cennik& cennik, QString* blad)
{
    std::vector<QStringList> stawki;
    for (const QString& typ : cennik.typy()) {
        const Cennik::Stawka s = cennik.stawka(typ);
        stawki.push_back({typ, kwota(s.cenaDzien), kwota(s.kaucja), kwota(s.karaDzien), kwota(s.karaUszkodzenie), kwota(s.karaZgubienie),
                          niezerowa(kwota(s.cenaGodzina)), niezerowa(kwota(s.cenaWeekend)), niezerowa(kwota(s.cenaTydzien))});
    }
    std::vector<QStringList> komplety;
    for (const Cennik::Komplet& k : cennik.komplety()) {
        komplety.push_back({k.nazwa, k.typy.join('+'), QString::number(k.rabatProcent)});
    }
    std::vector<QStringList> naprawy;
    for (const Cennik::Naprawa& n : cennik.naprawy()) naprawy.push_back({n.typ, n.nazwa, kwota(n.kwota)});
    const Cennik::Zasady& z = cennik.zasady();
    return zapiszRekordy("cennik.txt", "typ;cena_dzien;kaucja;kara_dzien;kara_uszkodzenie;kara_zgubienie;cena_godzina;cena_weekend;cena_tydzien",
                         stawki, blad)
        && zapiszRekordy("komplety.txt", "nazwa;typy;rabat_procent", komplety, blad)
        && zapiszRekordy("naprawy.txt", "typ;nazwa;kwota", naprawy, blad)
        && zapiszRekordy("oplaty.txt", "nazwa;kwota (za sztukę)",
                         {{"zwrot_w_innym_oddziale", kwota(cennik.oplaty().zwrotWInnymOddziale)},
                          {"zamowienie_z_innego_oddzialu", kwota(cennik.oplaty().zamowienie)}}, blad)
        && zapiszRekordy("zasady.txt", "nazwa;wartosc (0 = wyłączone)",
                         {{"staly_klient_od", QString::number(z.stalyKlientOd)},
                          {"staly_klient_rabat", QString::number(z.stalyKlientRabat)},
                          {"przeglad_co", QString::number(z.przegladCo)},
                          {"blokada_minut", QString::number(z.blokadaMinut)}}, blad);
}

bool RepozytoriumPlikowe::zapiszPracownikow(const std::vector<Pracownik>& pracownicy, QString* blad)
{
    std::vector<QStringList> rekordy;
    for (const Pracownik& p : pracownicy) {
        rekordy.push_back({p.login(), p.imie(), p.nazwisko(), p.skrotPin(), p.kierownik() ? Pracownik::nazwaRoli(p.rola()) : QString()});
    }
    return zapiszRekordy("pracownicy.txt", "login;imie;nazwisko;skrot_pin;rola", rekordy, blad);
}

bool RepozytoriumPlikowe::zapiszOddzialy(const std::vector<Oddzial>& oddzialy, QString* blad)
{
    std::vector<QStringList> rekordy;
    for (const Oddzial& o : oddzialy) {
        rekordy.push_back({o.id(), o.telefon(), o.maPolozenie() ? QString::number(o.szerokosc(), 'f', 6) : QString(),
                           o.maPolozenie() ? QString::number(o.dlugosc(), 'f', 6) : QString(), o.zapisGodzin()});
    }
    return zapiszRekordy("oddzialy.txt", "id;telefon;szerokosc;dlugosc;godziny", rekordy, blad);
}
