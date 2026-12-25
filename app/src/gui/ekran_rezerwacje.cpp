#include "gui/ekran_rezerwacje.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "dane/siec_oddzialow.h"
#include "gui/kwota.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_SZARY = "#6e7781";
const char* KOLOR_UWAGA = "#bc4c00";

enum Kolumna { KolNumer, KolOdbior, KolZwrot, KolKlient, KolTelefon, KolSprzet, KolCena, KolUwagi, LiczbaKolumn };

QString dzien(const QDate& data)
{
    return QLocale(QLocale::Polish).toString(data, "ddd d.MM");   // „pt. 25.12”
}

}  // namespace

EkranRezerwacje::EkranRezerwacje(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_stan = new QLabel;
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko, telefon albo numer rezerwacji");
    m_szukaj->setClearButtonEnabled(true);
    auto* odswiez = new QPushButton("Odśwież");
    auto* gora = new QHBoxLayout;
    gora->addWidget(m_stan, 1);
    gora->addWidget(odswiez);

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"Numer", "Odbiór", "Zwrot", "Klient", "Telefon", "Sprzęt", "Cena", "Uwagi"});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolSprzet, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);

    m_anuluj = new QPushButton("Anuluj rezerwację…");
    m_wydaj = new QPushButton("Wydaj sprzęt");
    m_wydaj->setDefault(true);
    auto* akcje = new QHBoxLayout;
    akcje->addStretch();
    akcje->addWidget(m_anuluj);
    akcje->addWidget(m_wydaj);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(m_szukaj);
    uklad->addWidget(m_tabela, 1);
    uklad->addLayout(akcje);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranRezerwacje::filtruj);
    connect(odswiez, &QPushButton::clicked, this, &EkranRezerwacje::pobierz);
    connect(m_tabela, &QTableWidget::itemSelectionChanged, this, &EkranRezerwacje::odswiezPrzyciski);
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &EkranRezerwacje::wydajZaznaczona);
    connect(m_wydaj, &QPushButton::clicked, this, &EkranRezerwacje::wydajZaznaczona);
    connect(m_anuluj, &QPushButton::clicked, this, &EkranRezerwacje::anulujZaznaczona);
    // Zmiana daty (symulacja czasu) zmienia, które rezerwacje są na dziś
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranRezerwacje::pokaz);
    ustawSiec(nullptr);
}

void EkranRezerwacje::ustawSiec(SiecOddzialow* siec)
{
    m_siec = siec;
    m_stan->setText(siec ? QString()
                         : QString("<span style='color:%1'>Serwer wyłączony – ten ekran działa tylko online</span>").arg(KOLOR_BLAD));
    odswiezPrzyciski();
}

void EkranRezerwacje::pobierz()
{
    if (!m_siec) return;
    m_siec->pobierzRezerwacje(this, [this](const QList<Rezerwacja>& rezerwacje, const QString& blad) {
        if (!blad.isEmpty()) {   // zostaje poprzednia lista
            m_stan->setText(QString("<span style='color:%1'>Nie udało się pobrać rezerwacji: %2</span>")
                                .arg(KOLOR_BLAD, blad.toHtmlEscaped()));
            return;
        }
        m_wypozyczalnia.ustawRezerwacje(rezerwacje);
        m_pobrano = QTime::currentTime();
        pokaz();
    });
}

void EkranRezerwacje::pokaz()
{
    const int wybrany = m_tabela->currentRow();
    const QString zaznaczony = wybrany >= 0 ? m_tabela->item(wybrany, KolNumer)->text() : QString();
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const QStringList zagrozone = m_wypozyczalnia.zagrozoneRezerwacje();
    int naDzisiaj = 0;

    m_tabela->blockSignals(true);
    m_tabela->clearSelection();
    m_tabela->setCurrentCell(-1, -1);
    m_tabela->setRowCount(0);
    for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
        const bool dzisiaj = r.dataOd() == dzis;
        naDzisiaj += dzisiaj ? 1 : 0;
        const QStringList komorki{r.id(), dzisiaj ? "dziś" : dzien(r.dataOd()), dzien(r.dataDo()), r.klient().pelneNazwisko(),
                                  r.klient().telefon(), r.opisSprzetu(), zl(r.cena()),
                                  zagrozone.contains(r.id()) ? "⚠ zabraknie sprzętu" : QString()};
        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        for (int kolumna = 0; kolumna < LiczbaKolumn; ++kolumna) {
            auto* komorka = new QTableWidgetItem(komorki[kolumna]);
            if (kolumna == KolUwagi || (kolumna == KolOdbior && dzisiaj)) komorka->setForeground(QColor(KOLOR_UWAGA));
            if (kolumna == KolUwagi) komorka->setToolTip("Zadzwoń do klienta: zaproponuj podobny sprzęt, inny oddział albo termin");
            m_tabela->setItem(wiersz, kolumna, komorka);
        }
        if (r.id() == zaznaczony) m_tabela->selectRow(wiersz);
    }
    m_tabela->blockSignals(false);
    filtruj();

    if (m_pobrano.isValid()) {
        const qsizetype ile = m_wypozyczalnia.rezerwacje().size();
        m_stan->setText(QString("<span style='color:%1'>%2 · dane z serwera z %3</span>")
                            .arg(KOLOR_SZARY, ile == 0 ? QString("Nikt nie czeka na odbiór")
                                                       : QString("Czeka na odbiór: %1, w tym dziś: %2").arg(ile).arg(naDzisiaj),
                                 m_pobrano.toString("HH:mm:ss")));
    }
    emit naDzis(naDzisiaj);
}

void EkranRezerwacje::filtruj()
{
    const QString fraza = m_szukaj->text().simplified();
    const QString cyfry = QString(fraza).remove(' ');
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        const QString telefon = m_tabela->item(wiersz, KolTelefon)->text().remove(' ');
        const bool pasuje = m_tabela->item(wiersz, KolNumer)->text().contains(fraza, Qt::CaseInsensitive)
                         || m_tabela->item(wiersz, KolKlient)->text().contains(fraza, Qt::CaseInsensitive)
                         || telefon.contains(cyfry);
        m_tabela->setRowHidden(wiersz, !pasuje);
    }
    // Ukryty wiersz nie może zostać zaznaczony – „Wydaj” dotyczyłoby rezerwacji, której nie widać
    const int wybrany = m_tabela->currentRow();
    if (wybrany >= 0 && m_tabela->isRowHidden(wybrany)) {
        m_tabela->clearSelection();
        m_tabela->setCurrentCell(-1, -1);
    }
    odswiezPrzyciski();
}

void EkranRezerwacje::odswiezPrzyciski()
{
    const bool mozna = m_siec && zaznaczona();
    m_wydaj->setEnabled(mozna);
    m_anuluj->setEnabled(mozna);
}

const Rezerwacja* EkranRezerwacje::zaznaczona() const
{
    const QList<QTableWidgetItem*> zaznaczone = m_tabela->selectedItems();
    if (zaznaczone.isEmpty()) return nullptr;
    const QString id = m_tabela->item(zaznaczone.first()->row(), KolNumer)->text();
    const QList<Rezerwacja>& lista = m_wypozyczalnia.rezerwacje();
    const auto znaleziona = std::find_if(lista.begin(), lista.end(), [&id](const Rezerwacja& r) { return r.id() == id; });
    return znaleziona == lista.end() ? nullptr : &*znaleziona;
}

// ------------------------------------------------------------------ akcje

void EkranRezerwacje::wydajZaznaczona()
{
    const Rezerwacja* wybrana = zaznaczona();
    if (!wybrana) return;
    const Rezerwacja rezerwacja = *wybrana;   // lista może się odświeżyć, gdy czekamy na odpowiedź
    if (rezerwacja.dataOd() != m_wypozyczalnia.zegar().dzis()
        && QMessageBox::question(this, "Rezerwacja " + rezerwacja.id(),
                                 "Odbiór jest zaplanowany na " + dzien(rezerwacja.dataOd()) + ". Wydać sprzęt już dzisiaj?")
               != QMessageBox::Yes) {
        return;
    }
    emit wydaj(rezerwacja);
}

void EkranRezerwacje::anulujZaznaczona()
{
    const Rezerwacja* wybrana = zaznaczona();
    if (!wybrana) return;
    const Rezerwacja rezerwacja = *wybrana;
    if (QMessageBox::question(this, "Rezerwacja " + rezerwacja.id(),
                              QString("Anulować tę rezerwację?\n\n%1, tel. %2\n%3\n\n"
                                      "Klient zobaczy to na swoim koncie, ale nie dostanie wiadomości – zadzwoń do niego.")
                                  .arg(rezerwacja.klient().pelneNazwisko(), rezerwacja.klient().telefon(), rezerwacja.opisSprzetu()))
        != QMessageBox::Yes) {
        return;
    }
    m_siec->anulujRezerwacje(rezerwacja.id(), this, [this, id = rezerwacja.id()](const QString& blad) {
        if (blad.isEmpty()) {
            emit komunikat("Anulowano rezerwację " + id, false);
        } else {
            QMessageBox::warning(this, "Rezerwacja " + id, "Nie anulowano: " + blad);
        }
        pobierz();
    });
}

void EkranRezerwacje::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    pokaz();   // stan sprzętu mógł się zmienić na innym ekranie
    pobierz();
}
