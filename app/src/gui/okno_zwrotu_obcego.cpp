#include "gui/okno_zwrotu_obcego.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/oplata_uszkodzenia.h"
#include "gui/pasek_platnosci.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_OK = "#1a7f37";

enum Kolumna { KolZwrot, KolUid, KolNazwa, KolUszkodzony, KolKary, KolDoplata, LiczbaKolumn };

QTableWidgetItem* poleWyboru(bool zaznaczone)
{
    auto* pole = new QTableWidgetItem;
    pole->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    pole->setCheckState(zaznaczone ? Qt::Checked : Qt::Unchecked);
    return pole;
}

}  // namespace

OknoZwrotuObcego::OknoZwrotuObcego(const Wypozyczalnia& wypozyczalnia, const ObceWypozyczenie& obce,
                                   const QString& zeskanowany, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_obce(obce)
{
    const Wypozyczenie& w = obce.wypozyczenie();
    setWindowTitle("Zwrot sprzętu z innego oddziału");
    setMinimumWidth(700);

    const int dni = w.dniSpoznienia(wypozyczalnia.zegar().dzis());
    const QString termin = dni > 0 ? QString("<span style='color:%1'><b>spóźnienie %2 dni</b></span>").arg(KOLOR_BLAD).arg(dni)
                                   : QString("<span style='color:%1'>w terminie</span>").arg(KOLOR_OK);
    auto* naglowek = new QLabel(QString("<h3>%1 &nbsp;·&nbsp; %2</h3>Wypożyczone w oddziale <b>%3</b>, termin %4"
                                        " &nbsp;·&nbsp; %5 &nbsp;·&nbsp; kaucja %6")
                                    .arg(w.id().toHtmlEscaped(), obce.klient().toHtmlEscaped(),
                                         w.oddzial().toHtmlEscaped(), w.opisTerminu(), termin, zl(w.kaucja())));
    naglowek->setTextFormat(Qt::RichText);

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"Zwrot", "UID", "Sprzęt", "Uszkodzony", "Kary", "Inny oddział"});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolNazwa, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionMode(QAbstractItemView::NoSelection);
    for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
        if (p.zwrocona()) continue;
        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        m_tabela->setItem(wiersz, KolZwrot, poleWyboru(p.uid() == zeskanowany));
        m_tabela->setItem(wiersz, KolUid, new QTableWidgetItem(p.uid()));
        m_tabela->setItem(wiersz, KolNazwa, new QTableWidgetItem(obce.sprzet(p.uid())->nazwa()));
        m_tabela->setItem(wiersz, KolUszkodzony, poleWyboru(false));
        for (int k : {KolKary, KolDoplata}) {
            auto* kwota = new QTableWidgetItem;
            kwota->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_tabela->setItem(wiersz, k, kwota);
        }
    }

    m_suma = new QLabel;
    m_suma->setTextFormat(Qt::RichText);
    m_suma->setWordWrap(true);
    m_platnosc = new PasekPlatnosci;

    auto* przyciski = new QDialogButtonBox;
    m_przyjmij = przyciski->addButton("Przyjmij zwrot", QDialogButtonBox::AcceptRole);
    m_przyjmij->setDefault(true);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(naglowek);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_suma);
    uklad->addWidget(m_platnosc);
    uklad->addWidget(przyciski);

    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_tabela, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* pole) {
        // Uszkodzony = też do zwrotu
        if (pole->column() == KolUszkodzony && pole->checkState() == Qt::Checked) {
            m_tabela->item(pole->row(), KolZwrot)->setCheckState(Qt::Checked);
            QTimer::singleShot(0, this, [this, wiersz = pole->row()] { ustalOplate(wiersz); });
        }
        if (pole->column() == KolZwrot && pole->checkState() != Qt::Checked) {
            m_tabela->item(pole->row(), KolUszkodzony)->setCheckState(Qt::Unchecked);
        }
        przelicz();
    });
    przelicz();
}

std::vector<OknoZwrotuObcego::Wybor> OknoZwrotuObcego::wybrane() const
{
    std::vector<Wybor> wynik;
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        if (m_tabela->item(wiersz, KolZwrot)->checkState() == Qt::Checked) {
            wynik.push_back({m_tabela->item(wiersz, KolUid)->text(),
                             m_tabela->item(wiersz, KolUszkodzony)->checkState() == Qt::Checked, oplata(wiersz)});
        }
    }
    return wynik;
}

double OknoZwrotuObcego::oplata(int wiersz) const
{
    const QVariant wpisana = m_tabela->item(wiersz, KolUszkodzony)->data(Qt::UserRole);
    return wpisana.isValid() ? wpisana.toDouble() : Wypozyczalnia::Z_CENNIKA;
}

void OknoZwrotuObcego::ustalOplate(int wiersz)
{
    const Sprzet* sztuka = m_obce.sprzet(m_tabela->item(wiersz, KolUid)->text());
    const StrategiaCeny& taryfa = m_wypozyczalnia.strategia(m_obce.wypozyczenie().taryfa());
    OknoOplaty okno(*sztuka, m_wypozyczalnia.cennik(), taryfa.karaZaUszkodzenie(*sztuka), this);
    const bool ok = okno.exec() == QDialog::Accepted;
    QTableWidgetItem* pole = m_tabela->item(wiersz, KolUszkodzony);
    m_tabela->blockSignals(true);
    pole->setCheckState(ok ? Qt::Checked : Qt::Unchecked);
    pole->setData(Qt::UserRole, ok ? QVariant(okno.kwota()) : QVariant());
    m_tabela->blockSignals(false);
    przelicz();
}

FormaPlatnosci OknoZwrotuObcego::forma() const
{
    return m_platnosc->forma();
}

bool OknoZwrotuObcego::przyjmijSkan(const QString& uid)
{
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        if (m_tabela->item(wiersz, KolUid)->text() == uid) {
            m_tabela->item(wiersz, KolZwrot)->setCheckState(Qt::Checked);
            return true;
        }
    }
    return false;
}

void OknoZwrotuObcego::przelicz()
{
    m_tabela->blockSignals(true);
    double suma = 0.0;
    int ile = 0;
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        const bool uszkodzony = m_tabela->item(wiersz, KolUszkodzony)->checkState() == Qt::Checked;
        const Wypozyczalnia::WynikZwrotu koszt =
            m_wypozyczalnia.kosztZwrotuObcego(m_obce, m_tabela->item(wiersz, KolUid)->text(), uszkodzony, oplata(wiersz));
        m_tabela->item(wiersz, KolKary)->setText(zl(koszt.kara - koszt.doplataOddzial));
        m_tabela->item(wiersz, KolDoplata)->setText(zl(koszt.doplataOddzial));
        if (m_tabela->item(wiersz, KolZwrot)->checkState() == Qt::Checked) {
            suma += koszt.kara;
            ++ile;
        }
    }
    m_tabela->blockSignals(false);

    QString tekst = QString("Do zwrotu: %1 szt., kary i dopłaty: <b>%2</b>").arg(ile).arg(zl(suma));
    const bool wszystko = ile > 0 && ile == m_tabela->rowCount();
    m_platnosc->setVisible(wszystko);
    if (wszystko) {
        const Wypozyczenie& w = m_obce.wypozyczenie();
        const double rozliczenie = w.kaucja() - w.sumaKar() - suma;
        m_platnosc->ustawKwote(-rozliczenie);
        tekst += QString("<br>To cały sprzęt z tego wypożyczenia – <b style='color:%1'>%2: %3</b>")
                     .arg(rozliczenie >= 0 ? KOLOR_OK : KOLOR_BLAD,
                          rozliczenie >= 0 ? "zwrot kaucji dla klienta" : "dopłata klienta", zl(qAbs(rozliczenie)));
    } else {
        tekst += "<br>Kaucja rozlicza się przy zwrocie ostatniej sztuki.";
    }
    m_suma->setText(tekst);
    m_przyjmij->setEnabled(ile > 0);
}
