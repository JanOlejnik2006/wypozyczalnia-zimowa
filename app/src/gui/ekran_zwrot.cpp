#include "gui/ekran_zwrot.h"

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_OK = "#1a7f37";
const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#57606a";

QString zl(double kwota)
{
    return QString::number(kwota, 'f', 2) + " zł";
}

enum Kolumna { KolUid, KolNazwa, KolCena, KolStatus, KolKara, LiczbaKolumn };

}  // namespace

EkranZwrot::EkranZwrot(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    auto* uklad = new QVBoxLayout(this);

    // --- Wypożyczenie zeskanowanej sztuki ---
    auto* grupa = new QGroupBox("Wypożyczenie");
    auto* ukladGrupy = new QVBoxLayout(grupa);
    m_naglowek = new QLabel;
    m_naglowek->setTextFormat(Qt::RichText);
    m_szczegoly = new QLabel;
    m_szczegoly->setTextFormat(Qt::RichText);
    ukladGrupy->addWidget(m_naglowek);
    ukladGrupy->addWidget(m_szczegoly);

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"UID", "Sprzęt", "Cena", "Status", "Kara"});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolNazwa, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    ukladGrupy->addWidget(m_tabela, 1);

    // --- Akcje ---
    auto* akcje = new QHBoxLayout;
    m_uszkodzony = new QCheckBox("Sprzęt uszkodzony");
    m_zwroc = new QPushButton("Zwróć");
    m_zwroc->setDefault(true);
    m_zgubiony = new QPushButton("Zgłoś zgubienie…");
    m_przedluz = new QPushButton("Przedłuż…");
    akcje->addWidget(m_uszkodzony);
    akcje->addWidget(m_zwroc);
    akcje->addWidget(m_zgubiony);
    akcje->addStretch();
    akcje->addWidget(m_przedluz);
    ukladGrupy->addLayout(akcje);
    uklad->addWidget(grupa, 1);

    // --- Rozliczenie ostatniej operacji ---
    auto* grupaWyniku = new QGroupBox("Rozliczenie");
    auto* ukladWyniku = new QVBoxLayout(grupaWyniku);
    m_wynik = new QLabel;
    m_wynik->setTextFormat(Qt::RichText);
    m_wynik->setWordWrap(true);
    ukladWyniku->addWidget(m_wynik);
    uklad->addWidget(grupaWyniku);

    connect(m_tabela, &QTableWidget::itemSelectionChanged, this, [this] {
        const QString uid = zaznaczonyUid();
        if (!uid.isEmpty()) m_uid = uid;
        odswiez();
    });
    connect(m_zwroc, &QPushButton::clicked, this, &EkranZwrot::zwroc);
    connect(m_zgubiony, &QPushButton::clicked, this, &EkranZwrot::zglosZgubienie);
    connect(m_przedluz, &QPushButton::clicked, this, &EkranZwrot::przedluz);
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranZwrot::odswiez);

    m_wynik->setText(QString("<span style='color:%1'>Tu pojawi się rozliczenie po zwrocie.</span>").arg(KOLOR_SZARY));
    odswiez();
}

// ------------------------------------------------------------------ skan i widok

void EkranZwrot::obsluzTag(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(u);
    if (!sztuka) {
        emit komunikat("Nieznany tag " + u, true);
        return;
    }
    const Wypozyczenie* w = m_wypozyczalnia.wypozyczenieSprzetu(u);
    if (!w) {
        emit komunikat(sztuka->nazwa() + " nie jest wypożyczony (" + stanDoWyswietlenia(sztuka->stan()) + ")", true);
        return;
    }
    m_idWypozyczenia = w->id();
    m_uid = u;
    m_uszkodzony->setChecked(false);
    odswiez();
    emit komunikat("Do zwrotu: " + sztuka->nazwa() + " z wypożyczenia " + w->id(), false);
}

QString EkranZwrot::zaznaczonyUid() const
{
    const QList<QTableWidgetItem*> zaznaczone = m_tabela->selectedItems();
    return zaznaczone.isEmpty() ? QString() : m_tabela->item(zaznaczone.first()->row(), KolUid)->text();
}

void EkranZwrot::odswiez()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    m_tabela->blockSignals(true);
    m_tabela->setRowCount(0);

    if (!w) {
        m_naglowek->setText("<h3>Zeskanuj sprzęt, który klient oddaje</h3>");
        m_szczegoly->clear();
        for (QWidget* p : {static_cast<QWidget*>(m_uszkodzony), static_cast<QWidget*>(m_zwroc),
                           static_cast<QWidget*>(m_zgubiony), static_cast<QWidget*>(m_przedluz)}) {
            p->setEnabled(false);
        }
        m_tabela->blockSignals(false);
        return;
    }

    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
    QString klientOpis = klient ? klient->pelneNazwisko().toHtmlEscaped() : w->idKlienta();
    if (klient && !klient->telefon().isEmpty()) klientOpis += ", tel. " + klient->telefon();
    m_naglowek->setText(QString("<h3>%1 &nbsp;·&nbsp; %2</h3>").arg(w->id(), klientOpis));

    QString termin;
    if (!w->otwarte()) {
        termin = QString("<span style='color:%1'><b>zamknięte</b></span>").arg(KOLOR_OK);
    } else if (w->przeterminowane(dzis)) {
        termin = QString("<span style='color:%1'><b>spóźnienie %2 dni</b></span>")
                     .arg(KOLOR_BLAD).arg(w->dniSpoznienia(dzis));
    } else {
        termin = QString("<span style='color:%1'>w terminie</span>").arg(KOLOR_OK);
    }
    m_szczegoly->setText(QString("Od %1 do %2 (%3 dni) &nbsp;·&nbsp; %4 &nbsp;·&nbsp; kaucja %5")
                             .arg(w->dataOd().toString("dd.MM.yyyy"), w->dataDo().toString("dd.MM.yyyy"))
                             .arg(w->liczbaDni())
                             .arg(termin, zl(w->kaucja())));

    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
        QString status = "do zwrotu";
        QString kolor;
        if (p.zwrocona()) {
            const bool zgubiona = sztuka && sztuka->stan() == StanSprzetu::Zgubiony;
            status = (zgubiona ? "zgubiona " : "zwrócona ") + p.dataZwrotu().toString("dd.MM.yyyy");
            kolor = zgubiona ? KOLOR_BLAD : KOLOR_SZARY;
        }
        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        const QStringList komorki = {p.uid(), sztuka ? sztuka->nazwa() : "?", zl(p.cena()), status,
                                     p.zwrocona() ? zl(p.kara()) : QString("—")};
        for (int k = 0; k < LiczbaKolumn; ++k) {
            auto* komorka = new QTableWidgetItem(komorki[k]);
            if (k == KolCena || k == KolKara) komorka->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (!kolor.isEmpty()) komorka->setForeground(QColor(kolor));
            m_tabela->setItem(wiersz, k, komorka);
        }
        if (p.uid() == m_uid) m_tabela->selectRow(wiersz);
    }
    m_tabela->blockSignals(false);

    const Wypozyczenie::Pozycja* wybrana = w->pozycja(m_uid);
    const bool moznaZwrocic = w->otwarte() && wybrana && !wybrana->zwrocona();
    m_uszkodzony->setEnabled(moznaZwrocic);
    m_zwroc->setEnabled(moznaZwrocic);
    m_zgubiony->setEnabled(moznaZwrocic);
    m_przedluz->setEnabled(w->otwarte());
}

// ------------------------------------------------------------------ akcje

void EkranZwrot::zwroc()
{
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(m_uid);
    if (!sztuka) return;
    const QString nazwa = sztuka->nazwa();
    const bool uszkodzony = m_uszkodzony->isChecked();

    Wypozyczalnia::WynikZwrotu wynik;
    QString blad;
    if (!m_wypozyczalnia.zwroc(m_uid, uszkodzony, &wynik, &blad)) {
        QMessageBox::warning(this, "Zwrot", "Nie udało się przyjąć zwrotu:\n" + blad);
        emit komunikat(blad, true);
        return;
    }
    pokazWynik(nazwa, uszkodzony ? "zwrócony uszkodzony" : "zwrócony", wynik);
    emit komunikat("Przyjęto zwrot: " + nazwa, false);
    m_uszkodzony->setChecked(false);
    odswiez();
}

void EkranZwrot::zglosZgubienie()
{
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(m_uid);
    if (!sztuka) return;
    const QString nazwa = sztuka->nazwa();
    if (QMessageBox::question(this, "Zgubienie",
                              "Zgłosić zgubienie: " + nazwa + "?\nKlient zapłaci karę za zgubienie.")
        != QMessageBox::Yes) {
        return;
    }

    Wypozyczalnia::WynikZwrotu wynik;
    QString blad;
    if (!m_wypozyczalnia.zglosZgubienie(m_uid, &wynik, &blad)) {
        QMessageBox::warning(this, "Zgubienie", "Nie udało się zgłosić zgubienia:\n" + blad);
        emit komunikat(blad, true);
        return;
    }
    pokazWynik(nazwa, "zgubiony", wynik);
    emit komunikat("Zgłoszono zgubienie: " + nazwa, false);
    odswiez();
}

void EkranZwrot::przedluz()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (!w) return;
    bool ok = false;
    const int dni = QInputDialog::getInt(this, "Przedłużenie",
                                         "Przedłużyć " + w->id() + " (do " + w->dataDo().toString("dd.MM.yyyy")
                                             + ") o ile dni?",
                                         1, 1, 60, 1, &ok);
    if (!ok) return;

    double doplata = 0.0;
    QString blad;
    if (!m_wypozyczalnia.przedluz(m_idWypozyczenia, dni, &doplata, &blad)) {
        QMessageBox::warning(this, "Przedłużenie", "Nie udało się przedłużyć:\n" + blad);
        emit komunikat(blad, true);
        return;
    }
    w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    m_wynik->setText(QString("Przedłużono <b>%1</b> o %2 dni – nowy termin: <b>%3</b>. "
                             "<b style='color:%4'>Dopłata klienta: %5</b>")
                         .arg(w->id())
                         .arg(dni)
                         .arg(w->dataDo().toString("dd.MM.yyyy"), KOLOR_UWAGA, zl(doplata)));
    emit komunikat("Przedłużono " + w->id(), false);
    odswiez();
}

void EkranZwrot::pokazWynik(const QString& nazwa, const QString& rodzaj, const Wypozyczalnia::WynikZwrotu& wynik)
{
    QStringList linie;
    linie << QString("<b>%1</b> – %2").arg(nazwa.toHtmlEscaped(), rodzaj);
    if (wynik.dniSpoznienia > 0) {
        linie << QString("Spóźnienie %1 dni: %2").arg(wynik.dniSpoznienia).arg(zl(wynik.karaSpoznienie));
    }
    if (wynik.karaUszkodzenie > 0) {
        linie << (rodzaj == "zgubiony" ? "Kara za zgubienie: " : "Kara za uszkodzenie: ") + zl(wynik.karaUszkodzenie);
    }
    linie << "Kara za tę sztukę: <b>" + zl(wynik.kara) + "</b>";

    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (wynik.wszystkoZwrocone && w) {
        QString koniec = QString("<br>Wypożyczenie <b>%1</b> zamknięte. Kaucja %2, kary razem %3 → ")
                             .arg(w->id(), zl(w->kaucja()), zl(w->sumaKar()));
        if (wynik.rozliczenie >= 0) {
            koniec += QString("<b style='color:%1; font-size:16px'>zwrot dla klienta: %2</b>").arg(KOLOR_OK, zl(wynik.rozliczenie));
        } else {
            koniec += QString("<b style='color:%1; font-size:16px'>dopłata klienta: %2</b>").arg(KOLOR_BLAD, zl(-wynik.rozliczenie));
        }
        linie << koniec;
    } else if (w) {
        linie << QString("<span style='color:%1'>Do zwrotu zostało: %2 szt.</span>")
                     .arg(KOLOR_SZARY).arg(w->liczbaNiezwroconych());
    }
    m_wynik->setText(linie.join("<br>"));
}

void EkranZwrot::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();
}
