// Raport – wspólna część wszystkich raportów: tekst z wyrównaną tabelą i zapis do pliku .txt.
// Klasy pochodne podają tylko tytuł, nazwę pliku, nagłówki, wiersze i (opcjonalnie) podsumowanie.

#include "raporty/raport.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QTime>
#include <algorithm>

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const QString ODSTEP = "  ";   // między kolumnami tabeli

// Jedna linia tabeli: komórki dopełnione spacjami do szerokości kolumn
QString linia(const QStringList& komorki, const std::vector<int>& szerokosci)
{
    QStringList czesci;
    for (std::size_t i = 0; i < szerokosci.size(); ++i) {
        const QString komorka = i < static_cast<std::size_t>(komorki.size()) ? komorki[i] : QString();
        czesci.append(komorka.leftJustified(szerokosci[i]));
    }
    return czesci.join(ODSTEP).trimmed();
}

}  // namespace

// ------------------------------------------------------------------ Raport::Wiersz

Raport::Wiersz::Wiersz(const QStringList& komorki)
    : m_komorki(komorki)
{
}

const QStringList& Raport::Wiersz::komorki() const
{
    return m_komorki;
}

// ------------------------------------------------------------------ Raport

QStringList Raport::podsumowanie(const Wypozyczalnia& wypozyczalnia) const
{
    return {QString("Liczba pozycji: %1").arg(wiersze(wypozyczalnia).size())};
}

QString Raport::tekst(const Wypozyczalnia& wypozyczalnia) const
{
    const Zegar& zegar = wypozyczalnia.zegar();
    const QStringList kolumny = naglowki();
    const std::vector<Wiersz> tabela = wiersze(wypozyczalnia);

    // Szerokość kolumny = najdłuższy tekst w kolumnie (nagłówek albo komórka)
    std::vector<int> szerokosci;
    for (const QString& naglowek : kolumny) {
        szerokosci.push_back(naglowek.size());
    }
    for (const Wiersz& wiersz : tabela) {
        for (int i = 0; i < wiersz.komorki().size() && i < static_cast<int>(szerokosci.size()); ++i) {
            szerokosci[i] = std::max(szerokosci[i], static_cast<int>(wiersz.komorki()[i].size()));
        }
    }

    QString data = zegar.dzis().toString("dd.MM.yyyy");
    if (zegar.symulacja()) {
        data += QString(" (symulacja czasu: %1%2 dni)")
                    .arg(zegar.przesuniecie() > 0 ? "+" : "")
                    .arg(zegar.przesuniecie());
    }

    QStringList linie;
    linie << tytul().toUpper()
          << "Oddział: " + wypozyczalnia.oddzial()
          << "Data: " + data
          << "";

    const QString naglowek = linia(kolumny, szerokosci);
    linie << naglowek << QString(naglowek.size(), '-');
    if (tabela.empty()) {
        linie << "(brak danych)";
    }
    for (const Wiersz& wiersz : tabela) {
        linie << linia(wiersz.komorki(), szerokosci);
    }

    linie << "";
    linie << podsumowanie(wypozyczalnia);
    return linie.join('\n') + '\n';
}

bool Raport::zapisz(const Wypozyczalnia& wypozyczalnia, const QString& folder,
                    QString* sciezka, QString* blad) const
{
    if (!QDir().mkpath(folder)) {
        if (blad) *blad = "nie można utworzyć folderu " + folder;
        return false;
    }

    // Data wg zegara aplikacji (symulowany czas), godzina prawdziwa – żeby pliki się nie nadpisywały
    const QString nazwa = QString("%1_%2_%3.txt")
                              .arg(nazwaPliku(),
                                   wypozyczalnia.zegar().dzis().toString("yyyy-MM-dd"),
                                   QTime::currentTime().toString("HHmmss"));
    const QString plik = QDir(folder).filePath(nazwa);

    QSaveFile zapis(plik);
    if (!zapis.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (blad) *blad = "nie można zapisać pliku " + plik + ": " + zapis.errorString();
        return false;
    }
    zapis.write(tekst(wypozyczalnia).toUtf8());
    if (!zapis.commit()) {
        if (blad) *blad = "nie można zapisać pliku " + plik + ": " + zapis.errorString();
        return false;
    }

    if (sciezka) *sciezka = QFileInfo(plik).absoluteFilePath();
    return true;
}
