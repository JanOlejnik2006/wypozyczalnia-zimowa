// RepozytoriumPlikowe – część Jana: przygotowanie folderu danych, odczyt/zapis rekordów, sprzęt, cennik, oddziały.
// Klienci, wypożyczenia i pozycje: repozytorium_plikowe_wypozyczenia.cpp (Mateusz).

#include "dane/repozytorium_plikowe.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>

#include "czytnik/czytnik.h"
#include "dane/szyfrowanie_plikow.h"

namespace {

const char* PLIK_SPRZETU = "sprzet.txt";
const char* PLIK_KLIENTOW = "klienci.txt";
const char* PLIK_WYPOZYCZEN = "wypozyczenia.txt";
const char* PLIK_POZYCJI = "pozycje.txt";
const char* PLIK_CENNIKA = "cennik.txt";
const char* PLIK_KOMPLETOW = "komplety.txt";
const char* PLIK_OPLAT = "oplaty.txt";
const char* PLIK_ODDZIALOW = "oddzialy.txt";
const char* PLIK_ZASAD = "zasady.txt";
const char* PLIK_NAPRAW = "naprawy.txt";

}  // namespace

RepozytoriumPlikowe::RepozytoriumPlikowe(const QString& folderDanych, const QString& folderPrzykladowy)
    : m_folderDanych(folderDanych), m_folderPrzykladowy(folderPrzykladowy)
{
}

bool RepozytoriumPlikowe::przygotuj(QString* blad, const QString& oddzial)
{
    QDir dane(m_folderDanych);
    if (!dane.exists() && !QDir().mkpath(m_folderDanych)) {
        if (blad) *blad = "nie można utworzyć folderu " + QDir(m_folderDanych).absolutePath();
        return false;
    }

    bool noweDane = true;
    for (const char* nazwa : {PLIK_SPRZETU, PLIK_KLIENTOW, PLIK_WYPOZYCZEN, PLIK_POZYCJI}) {
        noweDane = noweDane && !QFile::exists(sciezka(nazwa));
    }
    // Wypożyczenia na końcu: gdy kopiowanie się przerwie, zostaje sam sprzęt i klienci – spójne dane
    QStringList pliki{PLIK_CENNIKA, PLIK_KOMPLETOW, PLIK_OPLAT, PLIK_ZASAD, PLIK_NAPRAW, PLIK_ODDZIALOW, "firma.txt", "pracownicy.txt", PLIK_KLIENTOW};
    if (przykladDlaOddzialu(oddzial)) {
        pliki << PLIK_SPRZETU;
        if (noweDane) pliki << PLIK_WYPOZYCZEN << PLIK_POZYCJI;
    }
    for (const QString& nazwa : pliki) {
        if (!QFile::exists(sciezka(nazwa)) && !kopiujPrzyklad(nazwa, blad)) {
            return false;
        }
    }
    return true;
}

bool RepozytoriumPlikowe::przykladDlaOddzialu(const QString& oddzial) const
{
    QFile wzor(QDir(m_folderPrzykladowy).filePath(PLIK_SPRZETU));
    if (oddzial.isEmpty() || !wzor.open(QIODevice::ReadOnly)) {
        return true;
    }
    return QString::fromUtf8(wzor.readAll()).contains(";" + oddzial.trimmed().toUpper() + ";");
}

bool RepozytoriumPlikowe::kopiujPrzyklad(const QString& plik, QString* blad) const
{
    QFile wzor(QDir(m_folderPrzykladowy).filePath(plik));
    if (!wzor.exists()) {
        return true;
    }
    if (!wzor.open(QIODevice::ReadOnly)) {
        if (blad) *blad = "nie można odczytać " + wzor.fileName();
        return false;
    }
    QString tresc = QString::fromUtf8(wzor.readAll());

    // {dzis}, {dzis-3}, {dzis+2} → data; komentarze zostają bez zmian
    static const QRegularExpression wzorDaty("\\{dzis([+-]\\d+)?\\}");
    QStringList linie = tresc.split('\n');
    for (QString& linia : linie) {
        if (linia.startsWith('#')) continue;
        for (auto data = wzorDaty.match(linia); data.hasMatch(); data = wzorDaty.match(linia)) {
            linia.replace(data.capturedStart(), data.capturedLength(),
                          QDate::currentDate().addDays(data.captured(1).toInt()).toString("yyyy-MM-dd"));
        }
    }

    QSaveFile cel(sciezka(plik));
    if (!cel.open(QIODevice::WriteOnly) || cel.write(linie.join('\n').toUtf8()) < 0 || !cel.commit()) {
        if (blad) *blad = "nie można zapisać " + cel.fileName();
        return false;
    }
    return true;
}

bool RepozytoriumPlikowe::zrobKopie(const QDate& dzis, QString* blad) const
{
    const QDir kopie(QDir(m_folderDanych).filePath("kopie"));
    for (const QString& nazwa : kopie.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QDate dzien = QDate::fromString(nazwa.left(10), Qt::ISODate);   // także „2026-12-25 przed 14.30.05”
        if (dzien.isValid() && dzien.daysTo(dzis) > DNI_KOPII) QDir(kopie.filePath(nazwa)).removeRecursively();
    }
    const QString nazwa = dzis.toString(Qt::ISODate);
    return QDir(kopie.filePath(nazwa)).exists() || skopiujDane(nazwa, blad);
}

bool RepozytoriumPlikowe::skopiujDane(const QString& nazwa, QString* blad) const
{
    const QDir kopie(QDir(m_folderDanych).filePath("kopie"));
    const QString gotowa = kopie.filePath(nazwa);
    // Najpierw pod inną nazwą: przerwane kopiowanie nie może udawać całej kopii
    QDir robocza(gotowa + ".w-trakcie");
    robocza.removeRecursively();
    bool ok = QDir().mkpath(robocza.path());
    for (const QString& plik : QDir(m_folderDanych).entryList({"*.txt"}, QDir::Files)) {
        ok = ok && QFile::copy(sciezka(plik), robocza.filePath(plik));
    }
    ok = ok && QDir().rename(robocza.path(), gotowa);
    if (!ok && blad) *blad = "nie zrobiono kopii danych w " + QDir::toNativeSeparators(kopie.absolutePath());
    return ok;
}

QStringList RepozytoriumPlikowe::kopie() const
{
    QStringList wynik;
    const QDir folder(QDir(m_folderDanych).filePath("kopie"));
    for (const QString& nazwa : folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) {
        if (QDate::fromString(nazwa.left(10), Qt::ISODate).isValid() && !nazwa.endsWith(".w-trakcie")) wynik << nazwa;
    }
    return wynik;
}

bool RepozytoriumPlikowe::przywrocKopie(const QString& nazwa, QString* blad) const
{
    const QDir kopia(QDir(m_folderDanych).filePath("kopie/" + nazwa));
    const QStringList pliki = kopia.entryList({"*.txt"}, QDir::Files);
    if (!kopie().contains(nazwa) || pliki.isEmpty()) {
        if (blad) *blad = "nie ma kopii " + nazwa;
        return false;
    }
    if (!skopiujDane(QDateTime::currentDateTime().toString("yyyy-MM-dd 'przed' HH.mm.ss"), blad)) {
        return false;
    }
    for (const QString& plik : pliki) {
        if (plik == "kolejka_sync.txt") continue;   // co czeka na wysłanie, musi dojść na serwer
        QFile zrodlo(kopia.filePath(plik));
        QSaveFile cel(sciezka(plik));
        if (!zrodlo.open(QIODevice::ReadOnly) || !cel.open(QIODevice::WriteOnly) || cel.write(zrodlo.readAll()) < 0 || !cel.commit()) {
            if (blad) *blad = "nie można zapisać " + cel.fileName() + "; dane sprzed zmiany są w folderze kopie";
            return false;
        }
    }
    // Zapisy, których w dniu kopii jeszcze nie było (np. pierwsze płatności), też się cofają; ustawienia zostają
    for (const char* plik : {PLIK_WYPOZYCZEN, PLIK_POZYCJI, "platnosci.txt", "odlozone.txt", "serwis.txt", "zamkniecia.txt", "notatka.txt"}) {
        if (!pliki.contains(plik) && QFile::exists(sciezka(plik)) && !QFile::remove(sciezka(plik))) {
            if (blad) *blad = "nie można usunąć " + sciezka(plik) + "; dane sprzed zmiany są w folderze kopie";
            return false;
        }
    }
    return true;
}

QString RepozytoriumPlikowe::opis() const
{
    return "pliki: " + QDir(m_folderDanych).path() + "/";
}

// ------------------------------------------------------------------ cennik

bool RepozytoriumPlikowe::wczytajCennik(Cennik& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_CENNIKA, {9, 6}, rekordy, blad)) {
        return false;
    }

    Cennik cennik;
    for (const Rekord& rekord : rekordy) {
        const QString& typ = rekord.pola[0];
        if (typ.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_CENNIKA, rekord, "brak typu sprzętu");
            return false;
        }
        if (cennik.zawiera(typ)) {
            if (blad) *blad = opisBledu(PLIK_CENNIKA, rekord, "typ „" + typ + "” występuje drugi raz");
            return false;
        }

        double kwoty[8] = {};
        for (int i = 0; i < 8; ++i) {
            if (i >= 5 && rekord.pola[i + 1].isEmpty()) {
                continue;   // stawki innych taryf są nieobowiązkowe
            }
            if (!liczba(rekord.pola[i + 1], kwoty[i]) || kwoty[i] < 0) {
                if (blad) *blad = opisBledu(PLIK_CENNIKA, rekord,
                                            "niepoprawna kwota „" + rekord.pola[i + 1] + "”");
                return false;
            }
        }

        Cennik::Stawka stawka;
        stawka.cenaDzien = kwoty[0];
        stawka.kaucja = kwoty[1];
        stawka.karaDzien = kwoty[2];
        stawka.karaUszkodzenie = kwoty[3];
        stawka.karaZgubienie = kwoty[4];
        stawka.cenaGodzina = kwoty[5];
        stawka.cenaWeekend = kwoty[6];
        stawka.cenaTydzien = kwoty[7];
        cennik.ustaw(typ, stawka);
    }

    if (cennik.pusty()) {
        if (blad) *blad = "brak cennika – plik " + sciezka(PLIK_CENNIKA) + " jest pusty albo go nie ma";
        return false;
    }
    if (!wczytajKomplety(cennik, blad) || !wczytajOplaty(cennik, blad) || !wczytajZasady(cennik, blad)
        || !wczytajNaprawy(cennik, blad)) {
        return false;
    }
    wynik = cennik;
    return true;
}

bool RepozytoriumPlikowe::wczytajOplaty(Cennik& cennik, QString* blad) const
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_OPLAT, {2}, rekordy, blad)) {
        return false;
    }
    Cennik::Oplaty oplaty;
    for (const Rekord& rekord : rekordy) {
        double kwotaOplaty = 0.0;
        QString problem;
        if (!liczba(rekord.pola[1], kwotaOplaty)) {
            problem = "niepoprawna kwota „" + rekord.pola[1] + "”";
        } else if (rekord.pola[0] == "zwrot_w_innym_oddziale") {
            oplaty.zwrotWInnymOddziale = kwotaOplaty;
        } else if (rekord.pola[0] == "zamowienie_z_innego_oddzialu") {
            oplaty.zamowienie = kwotaOplaty;
        } else {
            problem = "nieznana opłata „" + rekord.pola[0] + "”";
        }
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_OPLAT, rekord, problem);
            return false;
        }
    }
    cennik.ustawOplaty(oplaty);
    return true;
}

bool RepozytoriumPlikowe::wczytajZasady(Cennik& cennik, QString* blad) const
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_ZASAD, {2}, rekordy, blad)) {
        return false;
    }
    Cennik::Zasady zasady;
    for (const Rekord& rekord : rekordy) {
        const QString& nazwa = rekord.pola[0];
        double wartosc = 0.0;
        QString problem;
        if (!liczba(rekord.pola[1], wartosc) || wartosc < 0 || wartosc > (nazwa == "staly_klient_rabat" ? 99 : 1000))
                                                  problem = "niepoprawna wartość „" + rekord.pola[1] + "”";
        else if (nazwa == "staly_klient_od")      zasady.stalyKlientOd = int(wartosc);
        else if (nazwa == "staly_klient_rabat")   zasady.stalyKlientRabat = wartosc;
        else if (nazwa == "przeglad_co")          zasady.przegladCo = int(wartosc);
        else if (nazwa == "blokada_minut")        zasady.blokadaMinut = int(wartosc);
        else                                      problem = "nieznana zasada „" + nazwa + "”";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_ZASAD, rekord, problem);
            return false;
        }
    }
    cennik.ustawZasady(zasady);
    return true;
}

bool RepozytoriumPlikowe::wczytajNaprawy(Cennik& cennik, QString* blad) const
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_NAPRAW, {3}, rekordy, blad)) {
        return false;
    }
    for (const Rekord& rekord : rekordy) {
        Cennik::Naprawa naprawa{rekord.pola[0], rekord.pola[1], 0.0};
        QString problem;
        if (!cennik.zawiera(naprawa.typ))    problem = "brak typu „" + naprawa.typ + "” w cenniku";
        else if (naprawa.nazwa.isEmpty())    problem = "brak nazwy naprawy";
        else if (!liczba(rekord.pola[2], naprawa.kwota) || naprawa.kwota < 0)
                                             problem = "niepoprawna kwota „" + rekord.pola[2] + "”";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_NAPRAW, rekord, problem);
            return false;
        }
        cennik.dodajNaprawe(naprawa);
    }
    return true;
}

bool RepozytoriumPlikowe::wczytajKomplety(Cennik& cennik, QString* blad) const
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_KOMPLETOW, {3}, rekordy, blad)) {
        return false;
    }
    for (const Rekord& rekord : rekordy) {
        Cennik::Komplet komplet;
        komplet.nazwa = rekord.pola[0];
        for (const QString& typ : rekord.pola[1].split('+')) {
            komplet.typy.append(typ.trimmed());
        }

        QString problem;
        if (komplet.nazwa.isEmpty())        problem = "brak nazwy kompletu";
        else if (komplet.typy.size() < 2)   problem = "komplet musi mieć co najmniej dwa typy sprzętu";
        else if (!liczba(rekord.pola[2], komplet.rabatProcent) || komplet.rabatProcent <= 0
                 || komplet.rabatProcent >= 100)
                                            problem = "niepoprawny rabat „" + rekord.pola[2] + "”";
        for (const QString& typ : komplet.typy) {
            if (problem.isEmpty() && !cennik.zawiera(typ)) problem = "brak typu „" + typ + "” w cenniku";
            if (problem.isEmpty() && komplet.typy.count(typ) > 1) problem = "typ „" + typ + "” występuje drugi raz";
        }
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_KOMPLETOW, rekord, problem);
            return false;
        }
        cennik.dodajKomplet(komplet);
    }
    return true;
}

// ------------------------------------------------------------------ oddziały

bool RepozytoriumPlikowe::wczytajOddzialy(std::vector<Oddzial>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_ODDZIALOW, {5}, rekordy, blad)) {
        return false;
    }

    std::vector<Oddzial> oddzialy;
    QSet<QString> identyfikatory;
    for (const Rekord& rekord : rekordy) {
        const QString id = rekord.pola[0].toUpper();
        Oddzial oddzial(id, rekord.pola[1]);
        const bool maPolozenie = !rekord.pola[2].isEmpty() || !rekord.pola[3].isEmpty();
        double szerokosc = 0.0;
        double dlugosc = 0.0;

        QString problem;
        if (id.isEmpty())                       problem = "brak identyfikatora oddziału";
        else if (identyfikatory.contains(id))   problem = "oddział „" + id + "” występuje drugi raz";
        else if (maPolozenie && (!liczba(rekord.pola[2], szerokosc) || !liczba(rekord.pola[3], dlugosc)
                                 || qAbs(szerokosc) > 90 || qAbs(dlugosc) > 180))
                                                problem = "niepoprawne położenie „" + rekord.pola[2] + ";" + rekord.pola[3] + "”";
        else if (!oddzial.ustawGodziny(rekord.pola[4]))
                                                problem = "niepoprawne godziny „" + rekord.pola[4]
                                                          + "” (wzór: pn-pt 8:00-18:00, sb 9:00-14:00)";
        if (!problem.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_ODDZIALOW, rekord, problem);
            return false;
        }
        if (maPolozenie) {
            oddzial.ustawPolozenie(szerokosc, dlugosc);
        }
        identyfikatory.insert(id);
        oddzialy.push_back(oddzial);
    }
    wynik = std::move(oddzialy);
    return true;
}

// ------------------------------------------------------------------ sprzęt

bool RepozytoriumPlikowe::wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& wynik, QString* blad)
{
    std::vector<Rekord> rekordy;
    if (!wczytajRekordy(PLIK_SPRZETU, {7}, rekordy, blad)) {
        return false;
    }

    std::vector<std::unique_ptr<Sprzet>> sprzet;
    QSet<QString> uidy;
    for (const Rekord& rekord : rekordy) {
        const QString uid = rekord.pola[0].toUpper();
        const QString& typ = rekord.pola[1];
        const QString& nazwa = rekord.pola[2];
        const QString& oddzial = rekord.pola[4];
        const QString& lokalizacja = rekord.pola[5];
        const QString& cechy = rekord.pola[6];

        if (!Czytnik::poprawnyUid(uid)) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "niepoprawny UID „" + rekord.pola[0] + "”");
            return false;
        }
        if (uidy.contains(uid)) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "UID " + uid + " występuje drugi raz");
            return false;
        }
        if (nazwa.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "brak nazwy");
            return false;
        }

        // Fabryka tworzy obiekt właściwej klasy pochodnej – dalej program widzi tylko Sprzet
        std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, uid, nazwa);
        if (!sztuka) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "nieznany typ sprzętu „" + typ + "”");
            return false;
        }

        StanSprzetu stan;
        if (!stanZTekstu(rekord.pola[3], stan)) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "nieznany stan „" + rekord.pola[3] + "”");
            return false;
        }
        if (oddzial.isEmpty() || lokalizacja.isEmpty()) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord, "brak oddziału albo lokalizacji");
            return false;
        }
        // Polimorfizm: każdy rodzaj sam odczytuje swoje cechy
        if (!sztuka->ustawCechy(cechy)) {
            if (blad) *blad = opisBledu(PLIK_SPRZETU, rekord,
                                        "niepoprawne cechy „" + cechy + "” dla typu " + sztuka->typ());
            return false;
        }

        sztuka->ustawStan(stan);
        sztuka->ustawOddzial(oddzial.toUpper());
        sztuka->ustawLokalizacje(lokalizacja.toUpper());
        uidy.insert(uid);
        sprzet.push_back(std::move(sztuka));
    }

    wynik = std::move(sprzet);
    return true;
}

bool RepozytoriumPlikowe::zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& sprzet, QString* blad)
{
    std::vector<QStringList> rekordy;
    rekordy.reserve(sprzet.size());
    for (const std::unique_ptr<Sprzet>& sztuka : sprzet) {
        rekordy.push_back({sztuka->uid(), sztuka->typ(), sztuka->nazwa(), stanNaTekst(sztuka->stan()),
                           sztuka->oddzial(), sztuka->lokalizacja(), sztuka->cechyTekst()});
    }
    return zapiszRekordy(PLIK_SPRZETU, "uid;typ;nazwa;stan;oddzial;lokalizacja;cechy", rekordy, blad);
}

// ------------------------------------------------------------------ odczyt i zapis rekordów

QString RepozytoriumPlikowe::sciezka(const QString& plik) const
{
    return QDir(m_folderDanych).filePath(plik);
}

bool RepozytoriumPlikowe::wczytajRekordy(const QString& plik, const QList<int>& liczbyPol, std::vector<Rekord>& rekordy,
                                         QString* blad) const
{
    rekordy.clear();

    QFile wejscie(sciezka(plik));
    if (!wejscie.exists()) {
        return true;   // nowa instalacja – jeszcze nic nie zapisano
    }
    if (!wejscie.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (blad) *blad = "nie można otworzyć " + wejscie.fileName() + ": " + wejscie.errorString();
        return false;
    }

    QTextStream strumien(&wejscie);
    int numerLinii = 0;
    while (!strumien.atEnd()) {
        const QString linia = strumien.readLine();
        ++numerLinii;
        const QString przycieta = linia.trimmed();
        if (przycieta.isEmpty() || przycieta.startsWith('#')) {
            continue;
        }

        Rekord rekord;
        rekord.linia = numerLinii;
        for (const QString& pole : linia.split(';')) {
            rekord.pola.append(pole.trimmed());
        }
        for (QString& pole : rekord.pola) {
            if (!Szyfr::zaszyfrowane(pole)) continue;
            const std::optional<QString> tekst = m_szyfr ? m_szyfr->odszyfruj(pole) : std::nullopt;
            if (!tekst) {
                if (blad) *blad = opisBledu(plik, rekord, "nie można odszyfrować danych – brak klucza, inny klucz albo zmieniony plik");
                return false;
            }
            pole = *tekst;
        }
        if (!liczbyPol.contains(rekord.pola.size())) {
            if (blad) *blad = opisBledu(plik, rekord, QString("jest %1 pól, powinno być %2")
                                                           .arg(rekord.pola.size()).arg(liczbyPol.first()));
            return false;
        }
        while (rekord.pola.size() < liczbyPol.first()) {   // starszy format – bez nowych kolumn
            rekord.pola.append(QString());
        }
        rekordy.push_back(rekord);
    }
    return true;
}

bool RepozytoriumPlikowe::zapiszRekordy(const QString& plik, const QString& kolumny,
                                        const std::vector<QStringList>& rekordy, QString* blad) const
{
    if (!QDir().mkpath(m_folderDanych)) {
        if (blad) *blad = "nie można utworzyć folderu " + QDir(m_folderDanych).absolutePath();
        return false;
    }

    QSaveFile wyjscie(sciezka(plik));
    if (!wyjscie.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (blad) *blad = "nie można zapisać " + wyjscie.fileName() + ": " + wyjscie.errorString();
        return false;
    }

    QTextStream strumien(&wyjscie);
    strumien << "# " << kolumny << "\n";
    const QList<int> poufne = SzyfrowaniePlikow::poufneKolumny(plik);
    for (const QStringList& pola : rekordy) {
        QStringList czyste;
        for (QString pole : pola) {
            pole.replace(';', ' ').replace('\n', ' ').replace('\r', ' ');
            czyste.append(pole.trimmed());
        }
        if (m_szyfr) {
            for (int k : poufne) {
                if (k < czyste.size()) czyste[k] = m_szyfr->zaszyfruj(czyste[k]);
            }
        }
        strumien << czyste.join(';') << "\n";
    }
    strumien.flush();

    if (!wyjscie.commit()) {
        if (blad) *blad = "nie można zapisać " + wyjscie.fileName() + ": " + wyjscie.errorString();
        return false;
    }
    return true;
}

bool RepozytoriumPlikowe::liczba(const QString& tekst, double& wynik)
{
    bool ok = false;
    wynik = tekst.toDouble(&ok);   // toDouble zawsze z kropką, niezależnie od ustawień systemu
    return ok;
}

QString RepozytoriumPlikowe::kwota(double wartosc)
{
    return QString::number(wartosc, 'f', 2);
}

QString RepozytoriumPlikowe::opisBledu(const QString& plik, const Rekord& rekord, const QString& opis)
{
    return QString("%1, linia %2: %3").arg(plik).arg(rekord.linia).arg(opis);
}
