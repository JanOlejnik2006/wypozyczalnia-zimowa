#include "gui/klucz_danych.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

#include "dane/sejf_kluczy.h"
#include "dane/szyfrowanie_plikow.h"
#include "dokumenty/pdf.h"
#include "gui/wyglad.h"

namespace {

const char* USTAWIENIE = "kod_zapasowy_zapisany";

// Pyta, dopóki kod nie pasuje do danych; puste = zrezygnowano
std::optional<Szyfr> zapytajOKod(const QString& powod, const QString& probka)
{
    QString opis = powod + "\n\nWpisz kod zapasowy. Ma go kierownik, np. na wydruku. Bez niego nie da się odczytać nazwisk i telefonów.";
    QString kod;
    while (true) {
        bool ok = false;
        kod = QInputDialog::getText(nullptr, "Kod zapasowy do danych", opis, QLineEdit::Normal, kod, &ok);
        if (!ok) return std::nullopt;
        const std::optional<Szyfr> szyfr = Szyfr::zKodu(kod);
        if (szyfr && szyfr->odszyfruj(probka)) return szyfr;
        opis = szyfr ? "Ten kod jest poprawny, ale należy do innych danych." : "W kodzie jest literówka. Powinno być 7 grup po 4 znaki.";
    }
}

}  // namespace

KluczDanych::Wynik KluczDanych::przygotuj(SejfKluczy& sejf, const QString& folderDanych, bool pytac)
{
    Wynik wynik;
    const QString probka = SzyfrowaniePlikow::probka(folderDanych);
    QString tajne, bladSejfu;
    const SejfKluczy::Wynik odczyt = sejf.odczytaj(tajne, &bladSejfu);
    if (odczyt == SejfKluczy::Wynik::Jest) wynik.szyfr = Szyfr::zKodu(tajne);
    const bool pasuje = wynik.szyfr && (probka.isEmpty() || wynik.szyfr->odszyfruj(probka));

    if (!pasuje && !probka.isEmpty()) {
        const QString powod = odczyt == SejfKluczy::Wynik::Blad   ? "Nie można odczytać klucza do danych: " + bladSejfu + "."
                              : odczyt == SejfKluczy::Wynik::Brak ? QString("Na tym komputerze nie ma klucza do danych klientów.")
                                                                  : QString("Klucz na tym komputerze nie pasuje do tych danych.");
        wynik.szyfr = pytac ? zapytajOKod(powod, probka) : std::nullopt;
        if (!wynik.szyfr) {
            wynik.blad = powod + " Potrzebny jest kod zapasowy.";
            return wynik;
        }
        if (!sejf.zapisz(wynik.szyfr->kod(), &bladSejfu)) {
            wynik.ostrzezenie = "Program znów zapyta o kod przy następnym starcie: " + bladSejfu + ".";
        }
    } else if (!pasuje) {
        // Nic jeszcze nie jest zaszyfrowane. Nowy klucz tylko wtedy, gdy na pewno leży już w sejfie.
        const Szyfr nowy = Szyfr::losowy();
        if (odczyt != SejfKluczy::Wynik::Blad && pytac && sejf.zapisz(nowy.kod(), &bladSejfu)) {
            wynik.szyfr = nowy;
        } else {
            wynik.szyfr.reset();
            if (pytac) wynik.ostrzezenie = "Dane klientów NIE są szyfrowane: " + bladSejfu + ".";
            return wynik;
        }
    }
    QString blad;
    if (!SzyfrowaniePlikow::zaszyfrujStare(folderDanych, *wynik.szyfr, &blad)) wynik.ostrzezenie = "Część danych jest nadal czytelna: " + blad + ".";
    return wynik;
}

QString KluczDanych::kartaZKodem(const Szyfr& szyfr)
{
    return QString("<h1>Kod zapasowy do danych klientów</h1>"
                   "<p style='font-family:monospace; font-size:20pt'><b>%1</b></p>"
                   "<p>Program zapyta o ten kod na nowym komputerze albo po ponownej instalacji systemu. "
                   "Bez niego nie da się odczytać danych klientów ani kopii.</p>"
                   "<p><b>Trzymaj tę kartkę poza komputerem</b>, w miejscu dostępnym tylko dla kierownika. "
                   "Kto ma kod i pliki programu, odczyta dane wszystkich klientów.</p>"
                   "<p>Zapisano: %2. Oznaczenie klucza: %3.</p>")
        .arg(szyfr.kod(), QDate::currentDate().toString("dd.MM.yyyy"), szyfr.odcisk());
}

bool KluczDanych::kodZapisany(const Szyfr& szyfr)
{
    return Wyglad::ustawienia().value(USTAWIENIE).toString() == szyfr.odcisk();
}

void KluczDanych::pokazKod(const Szyfr& szyfr, QWidget* rodzic)
{
    QDialog okno(rodzic);
    okno.setWindowTitle("Kod zapasowy do danych klientów");
    okno.setMinimumWidth(560);
    auto* opis = new QLabel("Dane klientów są zaszyfrowane, a klucz jest tylko w tym komputerze. Gdy komputer się zepsuje, dane i kopie "
                            "da się odczytać <b>wyłącznie tym kodem</b>. Zapisz go i trzymaj poza komputerem.");
    opis->setWordWrap(true);
    auto* kod = new QLabel(szyfr.kod());
    QFont czcionka = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    czcionka.setPointSizeF(QApplication::font().pointSizeF() * 1.4);
    czcionka.setBold(true);
    kod->setFont(czcionka);
    kod->setAlignment(Qt::AlignCenter);
    kod->setMargin(12);
    kod->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* zapisany = new QCheckBox("Kod jest zapisany w bezpiecznym miejscu, nie przypominaj");
    zapisany->setChecked(kodZapisany(szyfr));
    auto* przyciski = new QDialogButtonBox;
    auto* kopiuj = przyciski->addButton("Kopiuj", QDialogButtonBox::ActionRole);
    auto* doPliku = przyciski->addButton("Zapisz do pliku (PDF)…", QDialogButtonBox::ActionRole);
    przyciski->addButton("Zamknij", QDialogButtonBox::RejectRole);
    auto* uklad = new QVBoxLayout(&okno);
    uklad->addWidget(opis);
    uklad->addWidget(kod);
    uklad->addWidget(zapisany);
    uklad->addWidget(przyciski);
    QObject::connect(kopiuj, &QPushButton::clicked, &okno, [&szyfr] { QApplication::clipboard()->setText(szyfr.kod()); });
    QObject::connect(doPliku, &QPushButton::clicked, &okno, [&] {
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        const QString plik = QFileDialog::getSaveFileName(&okno, "Zapisz kod zapasowy", folder + "/kod-zapasowy-wypozyczalnia.pdf", "PDF (*.pdf)");
        if (plik.isEmpty()) return;
        if (QFileInfo(plik).absoluteFilePath().startsWith(QDir("dane").absolutePath() + "/")) {
            QMessageBox::warning(&okno, okno.windowTitle(), "Nie w folderze z danymi: kto skopiuje folder, miałby dane razem z kodem.");
            return;
        }
        QString blad;
        if (!zapiszHtmlJakoPdf(kartaZKodem(szyfr), "Kod zapasowy", plik, &blad)) {
            QMessageBox::warning(&okno, okno.windowTitle(), "Nie zapisano: " + blad);
            return;
        }
        QMessageBox::information(&okno, okno.windowTitle(), "Zapisano. Wydrukuj plik albo przenieś go na pendrive, a potem usuń go z tego komputera.");
        zapisany->setChecked(true);
    });
    QObject::connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);
    okno.exec();
    Wyglad::ustawienia().setValue(USTAWIENIE, zapisany->isChecked() ? szyfr.odcisk() : QString());
}
