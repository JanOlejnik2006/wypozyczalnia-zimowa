#include "gui/ekran_przeterminowane.h"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";

enum Kolumna { KolId, KolKlient, KolTelefon, KolTermin, KolDni, KolSprzet, KolKara, LiczbaKolumn };

QString zl(double kwota)
{
    return QString::number(kwota, 'f', 2) + " zł";
}

}  // namespace

EkranPrzeterminowane::EkranPrzeterminowane(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_naglowek = new QLabel;

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels(
        {"Wypożyczenie", "Klient", "Telefon", "Termin", "Dni spóźnienia", "Sprzęt", "Kara do dziś"});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolSprzet, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);

    m_podsumowanie = new QLabel;
    m_podsumowanie->setStyleSheet("font-weight: bold;");

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_naglowek);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_podsumowanie);

    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranPrzeterminowane::odswiez);
    odswiez();
}

void EkranPrzeterminowane::odswiez()
{
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const StrategiaCeny& strategia = m_wypozyczalnia.strategia();
    m_naglowek->setText("Wypożyczenia po terminie na dzień " + dzis.toString("dd.MM.yyyy")
                        + (m_wypozyczalnia.zegar().symulacja() ? " (symulacja czasu)" : ""));

    m_tabela->setRowCount(0);
    double sumaKar = 0.0;
    const std::vector<const Wypozyczenie*> lista = m_wypozyczalnia.przeterminowane();
    for (const Wypozyczenie* w : lista) {
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        const int dni = w->dniSpoznienia(dzis);

        // Tylko sztuki jeszcze u klienta; kara – gdyby oddał je dziś
        QStringList sprzet;
        double kara = 0.0;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            if (p.zwrocona()) continue;
            const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
            if (!sztuka) {
                sprzet.append(p.uid());
                continue;
            }
            sprzet.append(sztuka->nazwa());
            kara += strategia.karaZaSpoznienie(*sztuka, dni);
        }
        sumaKar += kara;

        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        m_tabela->setItem(wiersz, KolId, new QTableWidgetItem(w->id()));
        m_tabela->setItem(wiersz, KolKlient, new QTableWidgetItem(klient ? klient->pelneNazwisko() : w->idKlienta()));
        m_tabela->setItem(wiersz, KolTelefon, new QTableWidgetItem(klient ? klient->telefon() : QString()));
        m_tabela->setItem(wiersz, KolTermin, new QTableWidgetItem(w->dataDo().toString("dd.MM.yyyy")));
        auto* poleDni = new QTableWidgetItem(QString::number(dni));
        poleDni->setForeground(QColor(KOLOR_BLAD));
        m_tabela->setItem(wiersz, KolDni, poleDni);
        m_tabela->setItem(wiersz, KolSprzet, new QTableWidgetItem(sprzet.join(", ")));
        m_tabela->setItem(wiersz, KolKara, new QTableWidgetItem(zl(kara)));
    }

    if (lista.empty()) {
        m_podsumowanie->setText("Brak przeterminowanych wypożyczeń.");
    } else {
        m_podsumowanie->setText(QString("Przeterminowanych: %1, naliczone kary do dziś: %2")
                                    .arg(lista.size())
                                    .arg(zl(sumaKar)));
    }
}

void EkranPrzeterminowane::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // zwroty na innych ekranach zmieniają listę
}
