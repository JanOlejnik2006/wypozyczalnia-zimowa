#include "dane/szyfrowanie_plikow.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QSaveFile>

#include "dane/szyfr.h"

namespace {

// Folder danych, a po nim foldery z kopiami, od najnowszej
QStringList foldery(const QString& folderDanych)
{
    QStringList wynik{folderDanych};
    const QDir kopie(QDir(folderDanych).filePath("kopie"));
    for (const QString& nazwa : kopie.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) wynik << kopie.filePath(nazwa);
    return wynik;
}

QStringList poufnePliki(const QString& folder)
{
    QStringList wynik;
    for (const QString& plik : QDir(folder).entryList({"*.txt"}, QDir::Files)) {
        if (!SzyfrowaniePlikow::poufneKolumny(plik).isEmpty()) wynik << QDir(folder).filePath(plik);
    }
    return wynik;
}

QStringList pola(const QString& plik, const QString& linia)
{
    QStringList wynik = linia.split(';');
    if (QFileInfo(plik).fileName() == "kolejka_sync.txt" && wynik.size() > 5) {   // ostatnie pole to JSON, może mieć średniki
        const QString dane = wynik.mid(4).join(';');
        wynik = wynik.mid(0, 4) << dane;
    }
    return wynik;
}

bool rekord(const QString& linia)
{
    return !linia.trimmed().isEmpty() && !linia.trimmed().startsWith('#');
}

bool wczytaj(const QString& plik, QStringList& linie)
{
    QFile wejscie(plik);
    if (!wejscie.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    linie = QString::fromUtf8(wejscie.readAll()).split('\n');
    return true;
}

}  // namespace

QList<int> SzyfrowaniePlikow::poufneKolumny(const QString& plik)
{
    static const QHash<QString, QList<int>> kolumny{
        {"klienci.txt", {1, 2, 3, 5, 6, 7, 8}},   // imię, nazwisko, telefon, wzrost, but, wiązania, opiekun
        {"wypozyczenia.txt", {11}},               // uwagi
        {"pozycje.txt", {6}},                     // uwagi
        {"platnosci.txt", {4}},                   // opis
        {"pracownicy.txt", {1, 2, 3}},            // imię, nazwisko, skrót PIN-u
        {"notatka.txt", {2}},
        {"kolejka_sync.txt", {4}},                // wiersze dla serwera, z nazwiskiem i telefonem
    };
    return kolumny.value(plik);
}

QString SzyfrowaniePlikow::probka(const QString& folderDanych)
{
    for (const QString& folder : foldery(folderDanych)) {
        for (const QString& plik : poufnePliki(folder)) {
            QStringList linie;
            wczytaj(plik, linie);
            for (const QString& linia : std::as_const(linie)) {
                if (!rekord(linia)) continue;
                for (const QString& pole : pola(plik, linia)) {
                    if (Szyfr::zaszyfrowane(pole.trimmed())) return pole.trimmed();
                }
            }
        }
    }
    return {};
}

bool SzyfrowaniePlikow::zaszyfrujStare(const QString& folderDanych, const Szyfr& szyfr, QString* blad)
{
    for (const QString& folder : foldery(folderDanych)) {
        for (const QString& plik : poufnePliki(folder)) {
            QStringList linie;
            bool ok = wczytaj(plik, linie);
            bool zmiany = false;
            for (QString& linia : linie) {
                if (!rekord(linia)) continue;
                QStringList czesci = pola(plik, linia);
                for (int k : poufneKolumny(QFileInfo(plik).fileName())) {
                    if (k >= czesci.size() || czesci[k].trimmed().isEmpty() || Szyfr::zaszyfrowane(czesci[k].trimmed())) continue;
                    const QString tekst = czesci[k].trimmed();
                    czesci[k] = szyfr.zaszyfruj(tekst);
                    ok = ok && szyfr.odszyfruj(czesci[k]) == tekst;   // czytelna wersja zaraz zniknie, więc najpierw sprawdzenie
                    zmiany = true;
                }
                linia = czesci.join(';');
            }
            if (ok && zmiany) {
                QSaveFile wyjscie(plik);
                ok = wyjscie.open(QIODevice::WriteOnly | QIODevice::Text) && wyjscie.write(linie.join('\n').toUtf8()) >= 0 && wyjscie.commit();
            }
            if (!ok) {
                if (blad) *blad = "nie można zaszyfrować pliku " + QDir::toNativeSeparators(plik);
                return false;
            }
        }
    }
    return true;
}
