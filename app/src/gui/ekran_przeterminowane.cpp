#include "gui/ekran_przeterminowane.h"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";

enum Kolumna { KolId, KolKlient, KolTelefon, KolTermin, KolDni, KolSprzet, KolKara, LiczbaKolumn };

}  // namespace

EkranPrzeterminowane::EkranPrzeterminowane(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_naglowek = new QLabel;

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels(
        {"Wypożyczenie", "Klient", "Telefon", "Termin", "Spóźnienie", "Sprzęt", "Kara do dziś"});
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

    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, [this](int wiersz) {
        emit otworz(m_tabela->item(wiersz, KolId)->text());
    });
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranPrzeterminowane::odswiez);
    odswiez();
}

void EkranPrzeterminowane::odswiez()
{
    const QDateTime teraz = m_wypozyczalnia.zegar().teraz();
    m_naglowek->setText("Wypożyczenia po terminie na " + teraz.toString("dd.MM.yyyy HH:mm")
                        + (m_wypozyczalnia.zegar().symulacja() ? " (symulacja czasu)" : "") + ". Dwuklik otwiera wypożyczenie.");

    m_tabela->setRowCount(0);
    double sumaKar = 0.0;
    const std::vector<const Wypozyczenie*> lista = m_wypozyczalnia.przeterminowane();
    for (const Wypozyczenie* w : lista) {
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());

        // Tylko sztuki jeszcze u klienta; kara – gdyby oddał je teraz
        QStringList sprzet;
        double kara = 0.0;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            if (p.zwrocona()) continue;
            const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
            sprzet.append(sztuka ? sztuka->nazwa() : p.uid());
            kara += m_wypozyczalnia.kosztZwrotu(p.uid(), StanSprzetu::Dostepny).karaSpoznienie;
        }
        sumaKar += kara;

        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        m_tabela->setItem(wiersz, KolId, new QTableWidgetItem(w->id()));
        m_tabela->setItem(wiersz, KolKlient, new QTableWidgetItem(klient ? klient->pelneNazwisko() : w->idKlienta()));
        m_tabela->setItem(wiersz, KolTelefon, new QTableWidgetItem(klient ? klient->telefon() : QString()));
        m_tabela->setItem(wiersz, KolTermin, new QTableWidgetItem(w->opisTerminu()));
        auto* poleDni = new QTableWidgetItem(w->opisSpoznienia(teraz));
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
    emit ile(static_cast<int>(lista.size()));
}

void EkranPrzeterminowane::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // zwroty na innych ekranach zmieniają listę
}
