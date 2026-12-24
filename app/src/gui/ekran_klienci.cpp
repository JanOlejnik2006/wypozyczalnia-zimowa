#include "gui/ekran_klienci.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_UWAGA = "#bc4c00";

enum KolumnaKlienta { KolId, KolImie, KolNazwisko, KolTelefon, KolOtwarte, KolUwagi, LiczbaKolumnKlienta };
enum KolumnaWypozyczenia { KolWId, KolWOd, KolWDo, KolWSprzet, KolWStatus, KolWKwota, LiczbaKolumnWypozyczenia };

QTableWidget* nowaTabela(const QStringList& naglowki, int rozciagana)
{
    auto* tabela = new QTableWidget(0, naglowki.size());
    tabela->setHorizontalHeaderLabels(naglowki);
    tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tabela->horizontalHeader()->setSectionResizeMode(rozciagana, QHeaderView::Stretch);
    tabela->verticalHeader()->hide();
    tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    return tabela;
}

}  // namespace

EkranKlienci::EkranKlienci(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    // --- Lista klientów ---
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko albo telefon");
    m_szukaj->setClearButtonEnabled(true);
    auto* nowy = new QPushButton("Nowy klient…");

    auto* gora = new QHBoxLayout;
    gora->addWidget(m_szukaj, 1);
    gora->addWidget(nowy);

    m_klienci = nowaTabela({"ID", "Imię", "Nazwisko", "Telefon", "Otwarte wypożyczenia", "Uwagi"}, KolUwagi);

    // --- Wybrany klient ---
    auto* grupa = new QGroupBox("Wypożyczenia klienta");
    auto* ukladGrupy = new QVBoxLayout(grupa);
    m_wybrany = new QLabel("Wybierz klienta z listy.");
    m_ostrzezenie = new QLabel;
    m_ostrzezenie->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    m_wypozyczenia = nowaTabela({"Wypożyczenie", "Od", "Do", "Sprzęt", "Status", "Cena + kary"}, KolWSprzet);
    ukladGrupy->addWidget(m_wybrany);
    ukladGrupy->addWidget(m_ostrzezenie);
    ukladGrupy->addWidget(m_wypozyczenia, 1);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(m_klienci, 3);
    uklad->addWidget(grupa, 2);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranKlienci::odswiez);
    connect(nowy, &QPushButton::clicked, this, &EkranKlienci::dodajKlienta);
    connect(m_klienci, &QTableWidget::itemSelectionChanged, this, &EkranKlienci::pokazWypozyczenia);
    // Zmiana daty (symulacja czasu) zmienia, kto ma przeterminowane wypożyczenia
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranKlienci::odswiez);

    odswiez();
}

// ------------------------------------------------------------------ lista klientów

void EkranKlienci::odswiez()
{
    const QString poprzedni = zaznaczonyId();
    const QString fraza = m_szukaj->text().trimmed();

    std::vector<const Klient*> lista;
    if (fraza.isEmpty()) {
        for (const Klient& klient : m_wypozyczalnia.klienci()) lista.push_back(&klient);
    } else {
        lista = m_wypozyczalnia.szukajKlientow(fraza);
    }

    m_klienci->blockSignals(true);
    m_klienci->setRowCount(0);
    for (const Klient* klient : lista) {
        int otwarte = 0;
        for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) {
            if (w->idKlienta() == klient->id()) ++otwarte;
        }

        const int wiersz = m_klienci->rowCount();
        m_klienci->insertRow(wiersz);
        m_klienci->setItem(wiersz, KolId, new QTableWidgetItem(klient->id()));
        m_klienci->setItem(wiersz, KolImie, new QTableWidgetItem(klient->imie()));
        m_klienci->setItem(wiersz, KolNazwisko, new QTableWidgetItem(klient->nazwisko()));
        m_klienci->setItem(wiersz, KolTelefon, new QTableWidgetItem(klient->telefon()));
        m_klienci->setItem(wiersz, KolOtwarte, new QTableWidgetItem(otwarte ? QString::number(otwarte) : QString()));
        auto* uwagi = new QTableWidgetItem(klient->konto().isEmpty() ? QString() : "konto na stronie");
        if (m_wypozyczalnia.maPrzeterminowane(klient->id())) {
            uwagi->setText("⚠ przeterminowane wypożyczenie" + (uwagi->text().isEmpty() ? QString() : ", " + uwagi->text()));
            uwagi->setForeground(QColor(KOLOR_UWAGA));
        }
        m_klienci->setItem(wiersz, KolUwagi, uwagi);

        if (klient->id() == poprzedni) m_klienci->selectRow(wiersz);
    }
    m_klienci->blockSignals(false);
    pokazWypozyczenia();
}

QString EkranKlienci::zaznaczonyId() const
{
    const QList<QTableWidgetItem*> zaznaczone = m_klienci->selectedItems();
    if (zaznaczone.isEmpty()) return QString();
    return m_klienci->item(zaznaczone.first()->row(), KolId)->text();
}

// ------------------------------------------------------------------ wypożyczenia wybranego klienta

void EkranKlienci::pokazWypozyczenia()
{
    m_wypozyczenia->setRowCount(0);
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(zaznaczonyId());
    if (!klient) {
        m_wybrany->setText("Wybierz klienta z listy.");
        m_ostrzezenie->clear();
        return;
    }

    m_wybrany->setText(QString("<b>%1</b> (%2), tel. %3")
                           .arg(klient->pelneNazwisko().toHtmlEscaped(), klient->id(),
                                klient->telefon().isEmpty() ? "–" : klient->telefon()));
    m_ostrzezenie->setText(m_wypozyczalnia.maPrzeterminowane(klient->id())
                               ? "Uwaga: klient ma przeterminowane wypożyczenie"
                               : QString());

    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    // Najnowsze na górze
    const std::vector<Wypozyczenie>& wszystkie = m_wypozyczalnia.wypozyczenia();
    for (auto it = wszystkie.rbegin(); it != wszystkie.rend(); ++it) {
        const Wypozyczenie& w = *it;
        if (w.idKlienta() != klient->id()) continue;

        QStringList sprzet;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
            sprzet.append(sztuka ? sztuka->nazwa() : p.uid());
        }

        QString status = w.otwarte() ? "otwarte" : "zamknięte";
        if (w.przeterminowane(dzis)) {
            status = QString("spóźnienie %1 dni").arg(w.dniSpoznienia(dzis));
        }

        const int wiersz = m_wypozyczenia->rowCount();
        m_wypozyczenia->insertRow(wiersz);
        m_wypozyczenia->setItem(wiersz, KolWId, new QTableWidgetItem(w.id()));
        m_wypozyczenia->setItem(wiersz, KolWOd, new QTableWidgetItem(w.dataOd().toString("dd.MM.yyyy")));
        m_wypozyczenia->setItem(wiersz, KolWDo, new QTableWidgetItem(w.opisTerminu()));
        m_wypozyczenia->setItem(wiersz, KolWSprzet, new QTableWidgetItem(sprzet.join(", ")));
        auto* poleStatusu = new QTableWidgetItem(status);
        if (w.przeterminowane(dzis)) poleStatusu->setForeground(QColor(KOLOR_UWAGA));
        m_wypozyczenia->setItem(wiersz, KolWStatus, poleStatusu);
        m_wypozyczenia->setItem(wiersz, KolWKwota, new QTableWidgetItem(
            QString::number(w.sumaCen() + w.sumaKar(), 'f', 2) + " zł"));
    }
}

// ------------------------------------------------------------------ nowy klient

void EkranKlienci::dodajKlienta()
{
    QDialog okno(this);
    okno.setWindowTitle("Nowy klient");
    auto* imie = new QLineEdit;
    auto* nazwisko = new QLineEdit;
    auto* telefon = new QLineEdit;
    telefon->setPlaceholderText("np. 600100200");
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* uklad = new QFormLayout(&okno);
    uklad->addRow("Imię:", imie);
    uklad->addRow("Nazwisko:", nazwisko);
    uklad->addRow("Telefon:", telefon);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);

    // Okno zostaje otwarte, dopóki dane są błędne
    QString idNowego;
    connect(przyciski, &QDialogButtonBox::accepted, &okno, [&] {
        QString blad;
        if (m_wypozyczalnia.dodajKlienta(imie->text(), nazwisko->text(), telefon->text(), &idNowego, &blad)) {
            okno.accept();
        } else {
            QMessageBox::warning(&okno, "Nowy klient", blad);
        }
    });
    if (okno.exec() != QDialog::Accepted) {
        return;
    }

    m_szukaj->blockSignals(true);
    m_szukaj->clear();
    m_szukaj->blockSignals(false);
    odswiez();
    for (int wiersz = 0; wiersz < m_klienci->rowCount(); ++wiersz) {
        if (m_klienci->item(wiersz, KolId)->text() == idNowego) {
            m_klienci->selectRow(wiersz);
            m_klienci->scrollToItem(m_klienci->item(wiersz, KolId));
        }
    }
    emit komunikat("Dodano klienta " + idNowego, false);
}

void EkranKlienci::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // klienci i wypożyczenia mogli dojść na innych ekranach
}
