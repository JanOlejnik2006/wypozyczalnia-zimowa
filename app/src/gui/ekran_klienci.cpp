#include "gui/ekran_klienci.h"

#include <QGroupBox>
#include <QHash>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "gui/okno_klienta.h"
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
    m_wiecej = new QLabel;

    // --- Wybrany klient ---
    auto* grupa = new QGroupBox("Wypożyczenia klienta");
    auto* ukladGrupy = new QVBoxLayout(grupa);
    m_wybrany = new QLabel("Wybierz klienta z listy.");
    m_ostrzezenie = new QLabel;
    m_ostrzezenie->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    m_wypozyczenia = nowaTabela({"Wypożyczenie", "Od", "Do", "Sprzęt", "Status", "Cena + kary"}, KolWSprzet);
    m_popraw = new QPushButton("Popraw dane…");
    m_usun = new QPushButton("Usuń…");
    auto* wybrany = new QHBoxLayout;
    wybrany->addWidget(m_wybrany, 1);
    wybrany->addWidget(m_popraw);
    wybrany->addWidget(m_usun);
    ukladGrupy->addLayout(wybrany);
    ukladGrupy->addWidget(m_ostrzezenie);
    ukladGrupy->addWidget(m_wypozyczenia, 1);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(m_klienci, 3);
    uklad->addWidget(m_wiecej);
    uklad->addWidget(grupa, 2);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranKlienci::odswiez);
    connect(nowy, &QPushButton::clicked, this, &EkranKlienci::dodajKlienta);
    connect(m_popraw, &QPushButton::clicked, this, &EkranKlienci::poprawKlienta);
    connect(m_usun, &QPushButton::clicked, this, &EkranKlienci::usunKlienta);
    connect(m_klienci, &QTableWidget::itemSelectionChanged, this, &EkranKlienci::pokazWypozyczenia);
    // Zmiana daty (symulacja czasu) zmienia, kto ma przeterminowane wypożyczenia
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranKlienci::odswiez);

    odswiez();
}

// ------------------------------------------------------------------ lista klientów

void EkranKlienci::odswiez()
{
    const QString poprzedni = zaznaczonyId();

    QHash<QString, int> otwarte;   // ID klienta → ile ma otwartych wypożyczeń
    for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) ++otwarte[w->idKlienta()];
    const QSet<QString> spoznieni = m_wypozyczalnia.spoznieni();
    const std::vector<const Klient*> znalezieni = m_wypozyczalnia.szukajKlientow(m_szukaj->text());

    m_klienci->blockSignals(true);
    m_klienci->setRowCount(0);
    for (const Klient* klient : znalezieni) {
        if (m_klienci->rowCount() == MAKS_WIERSZY) break;
        const int wiersz = m_klienci->rowCount();
        m_klienci->insertRow(wiersz);
        m_klienci->setItem(wiersz, KolId, new QTableWidgetItem(klient->id()));
        m_klienci->setItem(wiersz, KolImie, new QTableWidgetItem(klient->imie()));
        m_klienci->setItem(wiersz, KolNazwisko, new QTableWidgetItem(klient->nazwisko()));
        m_klienci->setItem(wiersz, KolTelefon, new QTableWidgetItem(klient->telefon()));
        const int ile = otwarte.value(klient->id());
        m_klienci->setItem(wiersz, KolOtwarte, new QTableWidgetItem(ile ? QString::number(ile) : QString()));
        auto* uwagi = new QTableWidgetItem(klient->konto().isEmpty() ? QString() : "konto na stronie");
        if (spoznieni.contains(klient->id())) {
            uwagi->setText("⚠ przeterminowane wypożyczenie" + (uwagi->text().isEmpty() ? QString() : ", " + uwagi->text()));
            uwagi->setForeground(QColor(KOLOR_UWAGA));
        }
        m_klienci->setItem(wiersz, KolUwagi, uwagi);

        if (klient->id() == poprzedni) m_klienci->selectRow(wiersz);
    }
    m_klienci->blockSignals(false);
    m_wiecej->setText(QString("Pokazano %1 z %2. Wpisz nazwisko albo telefon.").arg(MAKS_WIERSZY).arg(znalezieni.size()));
    m_wiecej->setVisible(znalezieni.size() > MAKS_WIERSZY);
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
    m_popraw->setEnabled(klient);
    m_usun->setEnabled(klient);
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

// ------------------------------------------------------------------ nowy klient, poprawianie i usuwanie

void EkranKlienci::dodajKlienta()
{
    OknoKlienta okno(m_wypozyczalnia, QString(), this);
    if (okno.exec() != QDialog::Accepted) {
        return;
    }

    // Nowy jest na końcu listy, więc przy wielu klientach byłoby go nie widać
    m_szukaj->blockSignals(true);
    m_szukaj->setText(m_wypozyczalnia.znajdzKlienta(okno.idKlienta())->pelneNazwisko());
    m_szukaj->blockSignals(false);
    odswiez();
    for (int wiersz = 0; wiersz < m_klienci->rowCount(); ++wiersz) {
        if (m_klienci->item(wiersz, KolId)->text() == okno.idKlienta()) {
            m_klienci->selectRow(wiersz);
            m_klienci->scrollToItem(m_klienci->item(wiersz, KolId));
        }
    }
    emit komunikat("Dodano klienta " + okno.idKlienta(), false);
}

void EkranKlienci::poprawKlienta()
{
    OknoKlienta okno(m_wypozyczalnia, zaznaczonyId(), this);
    if (okno.exec() != QDialog::Accepted) {
        return;
    }
    odswiez();
    emit komunikat("Zapisano dane klienta " + okno.idKlienta(), false);
}

void EkranKlienci::usunKlienta()
{
    const QString tytul = "Usuwanie klienta";
    QString blad;
    const QString id = zaznaczonyId();
    const Klient* klient = m_wypozyczalnia.klientDoUsuniecia(id, &blad);
    if (!klient) {
        QMessageBox::information(this, tytul, "Nie można teraz usunąć klienta: " + blad + ".");
        return;
    }
    QString pytanie = "Usunąć z tego oddziału dane: " + klient->pelneNazwisko() + "?\n\nTego nie da się cofnąć.";
    if (!klient->konto().isEmpty()) pytanie += " Konto na stronie klient usuwa sam, po zalogowaniu.";
    if (QMessageBox::question(this, tytul, pytanie, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    if (!m_wypozyczalnia.usunKlienta(id, &blad)) {
        QMessageBox::warning(this, tytul, "Nie usunięto: " + blad);
        return;
    }
    odswiez();
    emit komunikat("Usunięto dane klienta " + id, false);
}

void EkranKlienci::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // klienci i wypożyczenia mogli dojść na innych ekranach
}
