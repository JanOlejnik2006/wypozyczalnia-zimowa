// RepozytoriumPlikowe – część Jana: przygotowanie folderu danych, odczyt/zapis rekordów, sprzęt, cennik.
// Klienci, wypożyczenia i pozycje: repozytorium_plikowe_wypozyczenia.cpp (Mateusz).

#include "dane/repozytorium_plikowe.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>

namespace {

const char* PLIK_CENNIKA = "cennik.txt";

// Wszystkie pliki danych – przygotuj() kopiuje brakujące z folderu przykładowego
const char* PLIKI_DANYCH[] = {"sprzet.txt", "klienci.txt", "wypozyczenia.txt", "pozycje.txt", "cennik.txt"};

}  // namespace

RepozytoriumPlikowe::RepozytoriumPlikowe(const QString& folderDanych, const QString& folderPrzykladowy)
    : m_folderDanych(folderDanych), m_folderPrzykladowy(folderPrzykladowy)
{
}

bool RepozytoriumPlikowe::przygotuj(QString* blad)
{
    QDir dane(m_folderDanych);
    if (!dane.exists() && !QDir().mkpath(m_folderDanych)) {
        if (blad) *blad = "nie można utworzyć folderu " + QDir(m_folderDanych).absolutePath();
        return false;
    }

    for (const char* nazwa : PLIKI_DANYCH) {
        const QString cel = sciezka(nazwa);
        const QString wzor = QDir(m_folderPrzykladowy).filePath(nazwa);
        if (QFile::exists(cel) || !QFile::exists(wzor)) {
            continue;
        }
        if (!QFile::copy(wzor, cel)) {
            if (blad) *blad = "nie można skopiować " + wzor + " do " + cel;
            return false;
        }
        // kopia z repo może być tylko do odczytu – dane robocze muszą dać się zapisać
        QFile(cel).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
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
    if (!wczytajRekordy(PLIK_CENNIKA, 6, rekordy, blad)) {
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

        double kwoty[5];
        for (int i = 0; i < 5; ++i) {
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
        cennik.ustaw(typ, stawka);
    }

    if (cennik.pusty()) {
        if (blad) *blad = "brak cennika – plik " + sciezka(PLIK_CENNIKA) + " jest pusty albo go nie ma";
        return false;
    }
    wynik = cennik;
    return true;
}

// ------------------------------------------------------------------ sprzęt
// TYMCZASOWE zaślepki – właściwy odczyt/zapis, gdy będą klasy sprzętu (Sprzet::utworz, cechyTekst, ustawCechy).

bool RepozytoriumPlikowe::wczytajSprzet(std::vector<std::unique_ptr<Sprzet>>& /*wynik*/, QString* blad)
{
    if (blad) *blad = "odczyt sprzet.txt jeszcze nie zrobiony";
    return false;
}

bool RepozytoriumPlikowe::zapiszSprzet(const std::vector<std::unique_ptr<Sprzet>>& /*sprzet*/, QString* blad)
{
    if (blad) *blad = "zapis sprzet.txt jeszcze nie zrobiony";
    return false;
}

// ------------------------------------------------------------------ odczyt i zapis rekordów

QString RepozytoriumPlikowe::sciezka(const QString& plik) const
{
    return QDir(m_folderDanych).filePath(plik);
}

bool RepozytoriumPlikowe::wczytajRekordy(const QString& plik, int wymaganePola, std::vector<Rekord>& rekordy,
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
        if (wymaganePola > 0 && rekord.pola.size() != wymaganePola) {
            if (blad) *blad = opisBledu(plik, rekord, QString("jest %1 pól, powinno być %2")
                                                           .arg(rekord.pola.size()).arg(wymaganePola));
            return false;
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
    for (const QStringList& pola : rekordy) {
        QStringList czyste;
        for (QString pole : pola) {
            pole.replace(';', ' ').replace('\n', ' ').replace('\r', ' ');
            czyste.append(pole.trimmed());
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
