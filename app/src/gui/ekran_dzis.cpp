#include "gui/ekran_dzis.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

QGroupBox* grupa(QTableWidget* tabela)
{
    auto* wynik = new QGroupBox;
    (new QVBoxLayout(wynik))->addWidget(tabela);
    return wynik;
}

// Nazwy sztuk, które są jeszcze u klienta
QString uKlienta(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& w)
{
    QStringList nazwy;
    for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
        const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(p.uid());
        if (!p.zwrocona()) nazwy << (sztuka ? sztuka->nazwa() : p.uid());
    }
    return nazwy.join(", ");
}

}  // namespace

EkranDzis::EkranDzis(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_naglowek = new QLabel;
    m_naglowek->setStyleSheet("font-size: 20px; font-weight: bold;");
    m_podsumowanie = new QLabel;
    m_podsumowanie->setWordWrap(true);

    m_wydania = nowaTabela({"Klient", "Telefon", "Sprzęt"}, 2);
    m_zwroty = nowaTabela({"Klient", "Telefon", "Godzina", "Sprzęt"}, 3);
    m_spoznione = nowaTabela({"Klient", "Telefon", "Spóźnienie", "Sprzęt"}, 3);
    m_grupaWydania = grupa(m_wydania);
    m_grupaZwroty = grupa(m_zwroty);
    m_grupaSpoznione = grupa(m_spoznione);

    auto* tabele = new QGridLayout;
    tabele->addWidget(m_grupaWydania, 0, 0);
    tabele->addWidget(m_grupaZwroty, 0, 1);
    tabele->addWidget(m_grupaSpoznione, 1, 0, 1, 2);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_naglowek);
    uklad->addWidget(m_podsumowanie);
    uklad->addLayout(tabele, 1);
    uklad->addWidget(new QLabel("Zeskanuj sprzęt: wolny otworzy wypożyczenie, wypożyczony otworzy zwrot. Dwuklik na liście robi to samo bez skanu."));

    connect(m_wydania, &QTableWidget::cellDoubleClicked, this, [this](int wiersz) {
        const QString id = m_wydania->item(wiersz, 0)->data(Qt::UserRole).toString();
        for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
            if (r.id() != id) continue;
            const Rezerwacja rezerwacja = r;   // lista może się odświeżyć w trakcie wydawania
            emit wydaj(rezerwacja);
            return;
        }
    });
    for (QTableWidget* tabela : {m_zwroty, m_spoznione}) {
        connect(tabela, &QTableWidget::cellDoubleClicked, this, [this, tabela](int wiersz) {
            emit otworz(tabela->item(wiersz, 0)->data(Qt::UserRole).toString());
        });
    }
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranDzis::odswiez);
    odswiez();
}

QString EkranDzis::podsumowanie() const
{
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    int wydane = 0;
    int przyjete = 0;
    double przychod = 0.0;
    for (const Wypozyczenie& w : m_wypozyczalnia.wypozyczenia()) {
        if (w.cofniete()) continue;
        if (w.dataOd() == dzis) {
            ++wydane;
            przychod += w.sumaCen();
        }
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            if (p.dataZwrotu() != dzis || p.wymieniona()) continue;
            ++przyjete;
            przychod += p.kara();
        }
    }
    int wolne = 0;
    int doNaprawy = 0;
    for (const auto& sztuka : m_wypozyczalnia.sprzet()) {
        if (sztuka->staraNaklejka() || sztuka->lokalizacja() != m_wypozyczalnia.oddzial()) continue;
        if (sztuka->dostepny()) ++wolne;
        if (sztuka->stan() == StanSprzetu::WSerwisie || sztuka->stan() == StanSprzetu::Uszkodzony) ++doNaprawy;
    }
    return QString("Wypożyczeń dzisiaj: <b>%1</b> &nbsp;·&nbsp; przyjęte sztuki: <b>%2</b> &nbsp;·&nbsp; przychód: <b>%3</b>"
                   " &nbsp;·&nbsp; wolny sprzęt: <b>%4</b> &nbsp;·&nbsp; uszkodzony i w serwisie: <b>%5</b>")
        .arg(wydane).arg(przyjete).arg(zl(przychod)).arg(wolne).arg(doNaprawy);
}

void EkranDzis::odswiez()
{
    const QDateTime teraz = m_wypozyczalnia.zegar().teraz();
    QString dzien = QLocale(QLocale::Polish).toString(teraz.date(), "dddd, d MMMM");
    dzien[0] = dzien[0].toUpper();
    m_naglowek->setText(dzien);
    m_podsumowanie->setText(podsumowanie());

    m_wydania->setRowCount(0);
    for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
        if (r.dataOd() != teraz.date()) continue;
        dodajWiersz(m_wydania, {r.klient().pelneNazwisko(), r.klient().telefon(), r.opisSprzetu()}, r.id());
    }
    m_zwroty->setRowCount(0);
    m_spoznione->setRowCount(0);
    for (const Wypozyczenie* w : m_wypozyczalnia.otwarte()) {
        const bool spoznione = w->przeterminowane(teraz);
        if (!spoznione && w->dataDo() != teraz.date()) continue;
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        const QString kiedy = spoznione ? w->opisSpoznienia(teraz)
                                        : w->godziny() > 0 ? w->termin().toString("HH:mm") : QString("do zamknięcia");
        dodajWiersz(spoznione ? m_spoznione : m_zwroty,
                    {klient ? klient->pelneNazwisko() : w->idKlienta(), klient ? klient->telefon() : QString(), kiedy,
                     uKlienta(m_wypozyczalnia, *w)},
                    w->id());
    }
    m_grupaWydania->setTitle(QString("Rezerwacje do wydania: %1").arg(m_wydania->rowCount()));
    m_grupaZwroty->setTitle(QString("Mają dziś wrócić: %1").arg(m_zwroty->rowCount()));
    m_grupaSpoznione->setTitle(QString("Po terminie: %1").arg(m_spoznione->rowCount()));
}

void EkranDzis::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();
}
