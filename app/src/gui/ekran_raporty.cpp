#include "gui/ekran_raporty.h"

#include <QComboBox>
#include <QDateEdit>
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

#include "gui/wykres_slupkowy.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

enum Okres { CalyCzas, Dzisiaj, TenTydzien, TenMiesiac, WybraneDaty };

}  // namespace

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

    // --- Okres (tylko raporty, które go mają) ---
    m_okres = new QComboBox;
    m_okres->addItems({"Cały czas", "Dzisiaj", "Ten tydzień", "Ten miesiąc", "Wybrane daty"});   // kolejność jak w Okres
    m_od = new QDateEdit;
    m_do = new QDateEdit;
    for (QDateEdit* data : {m_od, m_do}) {
        data->setCalendarPopup(true);
        data->setDisplayFormat("dd.MM.yyyy");
        data->setDate(m_wypozyczalnia.zegar().dzis());
    }
    m_okresRaportu = new QWidget;
    auto* ukladOkresu = new QHBoxLayout(m_okresRaportu);
    ukladOkresu->setContentsMargins(0, 0, 0, 0);
    ukladOkresu->addWidget(new QLabel("Okres:"));
    ukladOkresu->addWidget(m_okres);
    ukladOkresu->addWidget(m_od);
    ukladOkresu->addWidget(new QLabel("–"));
    ukladOkresu->addWidget(m_do);
    ukladOkresu->addStretch(1);

    auto* odswiez = new QPushButton("Odśwież");
    auto* otworzFolder = new QPushButton("Otwórz folder raportów");
    m_excel = new QPushButton("Zapisz do Excela");
    m_zapisz = new QPushButton("Zapisz do pliku");
    m_zapisz->setDefault(true);

    auto* przyciski = new QHBoxLayout;
    przyciski->addWidget(odswiez);
    przyciski->addStretch(1);
    przyciski->addWidget(otworzFolder);
    przyciski->addWidget(m_excel);
    przyciski->addWidget(m_zapisz);

    auto* prawa = new QVBoxLayout;
    prawa->addWidget(m_okresRaportu);
    m_wykres = new WykresSlupkowy;
    prawa->addWidget(m_wykres);
    prawa->addWidget(new QLabel("Podgląd (tak będzie wyglądał plik):"));
    prawa->addWidget(m_podglad, 1);
    prawa->addLayout(przyciski);

    auto* uklad = new QHBoxLayout(this);
    uklad->addLayout(lewa);
    uklad->addLayout(prawa, 1);

    connect(m_lista, &QListWidget::currentRowChanged, this, &EkranRaporty::pokazPodglad);
    connect(odswiez, &QPushButton::clicked, this, &EkranRaporty::pokazPodglad);
    connect(m_okres, &QComboBox::currentIndexChanged, this, &EkranRaporty::zmienOkres);
    for (QDateEdit* data : {m_od, m_do}) {
        connect(data, &QDateEdit::dateChanged, this, &EkranRaporty::pokazPodglad);
    }
    connect(m_excel, &QPushButton::clicked, this, [this] { zapisz(Plik::Excel); });
    connect(m_zapisz, &QPushButton::clicked, this, [this] { zapisz(Plik::Tekst); });
    connect(otworzFolder, &QPushButton::clicked, this, [] {
        QDir().mkpath(FOLDER);
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(FOLDER).absolutePath()));
    });
    // Raporty liczą się wg daty z zegara – po zmianie daty podgląd jest nieaktualny
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranRaporty::zmienOkres);

    zmienOkres();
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

void EkranRaporty::zmienOkres()
{
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const int okres = m_okres->currentIndex();
    if (okres == Dzisiaj || okres == TenTydzien || okres == TenMiesiac) {
        const QDate od = okres == Dzisiaj ? dzis : okres == TenTydzien ? dzis.addDays(1 - dzis.dayOfWeek())
                                                                       : QDate(dzis.year(), dzis.month(), 1);
        for (QDateEdit* data : {m_od, m_do}) {
            const QSignalBlocker cisza(data);
            data->setDate(data == m_od ? od : dzis);
        }
    }
    m_od->setEnabled(okres == WybraneDaty);
    m_do->setEnabled(okres == WybraneDaty);
    pokazPodglad();
}

void EkranRaporty::pokazPodglad()
{
    const bool calyCzas = m_okres->currentIndex() == CalyCzas;
    for (const std::unique_ptr<Raport>& kazdy : m_raporty) {
        kazdy->ustawOkres(calyCzas ? QDate() : m_od->date(), calyCzas ? QDate() : m_do->date());
    }
    const Raport* raport = wybrany();
    m_okresRaportu->setVisible(raport && raport->maOkres());
    m_excel->setEnabled(raport != nullptr);
    m_zapisz->setEnabled(raport != nullptr);
    m_wykres->ustaw(raport ? raport->wykres(m_wypozyczalnia) : std::vector<Raport::Slupek>());
    m_podglad->setPlainText(raport ? raport->tekst(m_wypozyczalnia) : QString());
}

void EkranRaporty::zapisz(Plik rodzaj)
{
    const Raport* raport = wybrany();
    if (!raport) return;

    QString sciezka;
    QString blad;
    const bool ok = rodzaj == Plik::Excel ? raport->zapiszCsv(m_wypozyczalnia, FOLDER, &sciezka, &blad)
                                          : raport->zapisz(m_wypozyczalnia, FOLDER, &sciezka, &blad);
    if (!ok) {
        QMessageBox::warning(this, "Zapis raportu", blad);
        emit komunikat("Nie zapisano raportu: " + blad, true);
        return;
    }
    pokazPodglad();
    emit komunikat("Zapisano raport: " + QDir::toNativeSeparators(sciezka), false);
    if (rodzaj == Plik::Excel) QDesktopServices::openUrl(QUrl::fromLocalFile(sciezka));
}

void EkranRaporty::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    pokazPodglad();   // dane mogły się zmienić na innych ekranach
}
