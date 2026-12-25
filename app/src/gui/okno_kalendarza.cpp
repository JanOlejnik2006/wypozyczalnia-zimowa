#include "gui/okno_kalendarza.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

OknoKalendarza::OknoKalendarza(const Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_od(wypozyczalnia.zegar().dzis())
{
    setWindowTitle("Ile sprzętu będzie wolne");
    resize(820, 620);
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj, np. narty 170 albo kask");
    m_szukaj->setClearButtonEnabled(true);
    m_wczesniej = new QPushButton("◀ Tydzień wcześniej");
    auto* pozniej = new QPushButton("Tydzień później ▶");
    m_okres = new QLabel;
    m_okres->setAlignment(Qt::AlignCenter);
    for (QPushButton* p : {m_wczesniej, pozniej}) p->setAutoDefault(false);
    auto* gora = new QHBoxLayout;
    gora->addWidget(m_wczesniej);
    gora->addWidget(m_okres, 1);
    gora->addWidget(pozniej);
    m_tabela = nowaTabela(QStringList(DNI + 1, QString()), 0);
    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(m_szukaj);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(new QLabel("Liczba wolnych sztuk po odjęciu wypożyczonych i zarezerwowanych. Czerwone: nic nie zostaje."));

    connect(m_szukaj, &QLineEdit::textChanged, this, &OknoKalendarza::filtruj);
    connect(m_wczesniej, &QPushButton::clicked, this, [this] { m_od = m_od.addDays(-DNI); pokaz(); });
    connect(pozniej, &QPushButton::clicked, this, [this] { m_od = m_od.addDays(DNI); pokaz(); });
    pokaz();
}

void OknoKalendarza::pokaz()
{
    const QLocale polski(QLocale::Polish);
    QStringList naglowki{"Sprzęt"};
    for (int i = 0; i < DNI; ++i) naglowki << polski.toString(m_od.addDays(i), "ddd d.MM");
    m_tabela->setHorizontalHeaderLabels(naglowki);
    m_okres->setText(m_od.toString("dd.MM") + " – " + m_od.addDays(DNI - 1).toString("dd.MM.yyyy"));
    m_wczesniej->setEnabled(m_od > m_wypozyczalnia.zegar().dzis());

    m_tabela->setRowCount(0);
    for (const Rezerwacja::Pozycja& p : m_wypozyczalnia.rodzajeIRozmiary()) {
        const QList<int> wolne = m_wypozyczalnia.wolneWDniach(p, m_od, DNI);
        QStringList komorki{p.opis()};
        for (int ile : wolne) komorki << (ile < 0 ? QString("brakuje %1").arg(-ile) : QString::number(ile));
        dodajWiersz(m_tabela, komorki);
        for (int i = 0; i < DNI; ++i) {
            QTableWidgetItem* pole = m_tabela->item(m_tabela->rowCount() - 1, i + 1);
            pole->setTextAlignment(Qt::AlignCenter);
            if (wolne[i] <= 0) pole->setBackground(QColor(207, 34, 46, 60));   // półprzezroczyste – czytelne też w ciemnym motywie
        }
    }
    filtruj();
}

void OknoKalendarza::filtruj()
{
    const QStringList slowa = m_szukaj->text().split(' ', Qt::SkipEmptyParts);
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        const QString opis = m_tabela->item(wiersz, 0)->text();
        bool pasuje = true;
        for (const QString& slowo : slowa) pasuje = pasuje && opis.contains(slowo, Qt::CaseInsensitive);
        m_tabela->setRowHidden(wiersz, !pasuje);
    }
}
