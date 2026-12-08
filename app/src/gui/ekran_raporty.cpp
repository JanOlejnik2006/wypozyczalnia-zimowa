#include "gui/ekran_raporty.h"

#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

EkranRaporty::EkranRaporty(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    // --- Lista raportów ---
    m_lista = new QListWidget;
    m_lista->setMaximumWidth(260);

    auto* lewa = new QVBoxLayout;
    lewa->addWidget(new QLabel("Raport:"));
    lewa->addWidget(m_lista, 1);

    // --- Podgląd i przyciski ---
    m_podglad = new QPlainTextEdit;
    m_podglad->setReadOnly(true);
    m_podglad->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont stalaSzerokosc = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    stalaSzerokosc.setStyleHint(QFont::Monospace);   // kolumny raportu wyrównane spacjami
    m_podglad->setFont(stalaSzerokosc);

    auto* odswiez = new QPushButton("Odśwież");
    auto* otworzFolder = new QPushButton("Otwórz folder raportów");
    m_zapisz = new QPushButton("Zapisz do pliku");
    m_zapisz->setDefault(true);

    auto* przyciski = new QHBoxLayout;
    przyciski->addWidget(odswiez);
    przyciski->addStretch(1);
    przyciski->addWidget(otworzFolder);
    przyciski->addWidget(m_zapisz);

    auto* prawa = new QVBoxLayout;
    prawa->addWidget(new QLabel("Podgląd (tak będzie wyglądał plik):"));
    prawa->addWidget(m_podglad, 1);
    prawa->addLayout(przyciski);

    auto* uklad = new QHBoxLayout(this);
    uklad->addLayout(lewa);
    uklad->addLayout(prawa, 1);

    connect(m_lista, &QListWidget::currentRowChanged, this, &EkranRaporty::pokazPodglad);
    connect(odswiez, &QPushButton::clicked, this, &EkranRaporty::pokazPodglad);
    connect(m_zapisz, &QPushButton::clicked, this, &EkranRaporty::zapisz);
    connect(otworzFolder, &QPushButton::clicked, this, [] {
        QDir().mkpath(FOLDER);
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(FOLDER).absolutePath()));
    });
    // Raporty liczą się wg daty z zegara – po zmianie daty podgląd jest nieaktualny
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranRaporty::pokazPodglad);

    pokazPodglad();
}

void EkranRaporty::dodajRaport(std::unique_ptr<Raport> raport)
{
    m_lista->addItem(raport->tytul());
    m_raporty.push_back(std::move(raport));
    if (m_lista->currentRow() < 0) m_lista->setCurrentRow(0);
}

const Raport* EkranRaporty::wybrany() const
{
    const int indeks = m_lista->currentRow();
    if (indeks < 0 || indeks >= static_cast<int>(m_raporty.size())) return nullptr;
    return m_raporty[indeks].get();
}

void EkranRaporty::pokazPodglad()
{
    const Raport* raport = wybrany();
    m_zapisz->setEnabled(raport != nullptr);
    m_podglad->setPlainText(raport ? raport->tekst(m_wypozyczalnia) : QString());
}

void EkranRaporty::zapisz()
{
    const Raport* raport = wybrany();
    if (!raport) return;

    QString sciezka;
    QString blad;
    if (!raport->zapisz(m_wypozyczalnia, FOLDER, &sciezka, &blad)) {
        QMessageBox::warning(this, "Zapis raportu", blad);
        emit komunikat("Nie zapisano raportu: " + blad, true);
        return;
    }
    pokazPodglad();
    emit komunikat("Zapisano raport: " + QDir::toNativeSeparators(sciezka), false);
}

void EkranRaporty::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    pokazPodglad();   // dane mogły się zmienić na innych ekranach
}
