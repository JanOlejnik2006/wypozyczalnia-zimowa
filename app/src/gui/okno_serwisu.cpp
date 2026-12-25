#include "gui/okno_serwisu.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

OknoSerwisu::OknoSerwisu(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Serwis");
    resize(820, 600);
    m_opis = new QLabel;
    m_usterki = nowaTabela({"Naklejka", "Sprzęt", "Stan", "Usterka", "Od"}, 3);
    m_przeglady = nowaTabela({"Naklejka", "Sprzęt", "Cechy", "Wypożyczeń od przeglądu"}, 1);
    m_przeglady->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto* opisz = new QPushButton("Opis usterki…");
    auto* naprawione = new QPushButton("Naprawione, wraca do wypożyczania");
    auto* zrobiony = new QPushButton("Naostrzone i nasmarowane");
    auto* zamknij = new QPushButton("Zamknij");
    auto* przyUsterkach = new QHBoxLayout;
    przyUsterkach->addStretch();
    przyUsterkach->addWidget(opisz);
    przyUsterkach->addWidget(naprawione);
    auto* naDole = new QHBoxLayout;
    naDole->addWidget(zrobiony);
    naDole->addStretch();
    naDole->addWidget(zamknij);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(new QLabel("<b>Do naprawy</b>"));
    uklad->addWidget(m_usterki, 1);
    uklad->addLayout(przyUsterkach);
    uklad->addWidget(m_opis);
    uklad->addWidget(m_przeglady, 1);
    uklad->addLayout(naDole);
    connect(opisz, &QPushButton::clicked, this, &OknoSerwisu::opisz);
    connect(m_usterki, &QTableWidget::cellDoubleClicked, this, &OknoSerwisu::opisz);
    connect(naprawione, &QPushButton::clicked, this, &OknoSerwisu::napraw);
    connect(zrobiony, &QPushButton::clicked, this, &OknoSerwisu::przeglad);
    connect(zamknij, &QPushButton::clicked, this, &QDialog::accept);
    pokaz();
}

void OknoSerwisu::pokaz()
{
    m_usterki->setRowCount(0);
    for (const auto& s : m_wypozyczalnia.sprzet()) {
        if (s->staraNaklejka() || (s->stan() != StanSprzetu::WSerwisie && s->stan() != StanSprzetu::Uszkodzony)
            || s->lokalizacja() != m_wypozyczalnia.oddzial()) {
            continue;
        }
        const QString usterka = m_wypozyczalnia.zaplecze().usterka(s->uid());
        const auto wpisy = m_wypozyczalnia.zaplecze().wpisy(s->uid());
        dodajWiersz(m_usterki, {s->uid(), s->nazwa() + ", " + s->opisCech(), stanDoWyswietlenia(s->stan()),
                                usterka.isEmpty() ? "nieopisana" : usterka,
                                usterka.isEmpty() ? QString() : wpisy.front().data.toString("dd.MM")}, s->uid());
    }
    m_przeglady->setRowCount(0);
    const QMap<QString, int> doPrzegladu = m_wypozyczalnia.zaplecze().doPrzegladu();
    for (auto p = doPrzegladu.cbegin(); p != doPrzegladu.cend(); ++p) {
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(p.key());
        dodajWiersz(m_przeglady, {p.key(), s->nazwa(), s->opisCech(), QString::number(p.value())}, p.key());
    }
    const int co = m_wypozyczalnia.cennik().zasady().przegladCo;
    m_opis->setText(co > 0 ? QString("<b>Ostrzenie i smarowanie</b> (co %1 wypożyczeń)").arg(co)
                           : QString("<b>Ostrzenie i smarowanie</b> (wyłączone w cenniku, zakładka Zasady)"));
}

QString OknoSerwisu::zaznaczona(const QTableWidget* tabela) const
{
    return tabela->currentRow() < 0 ? QString() : tabela->item(tabela->currentRow(), 0)->data(Qt::UserRole).toString();
}

void OknoSerwisu::opisz()
{
    const QString uid = zaznaczona(m_usterki);
    if (uid.isEmpty()) return;
    bool ok = false;
    const QString opis = QInputDialog::getText(this, "Opis usterki", "Co trzeba naprawić?", QLineEdit::Normal,
                                               m_wypozyczalnia.zaplecze().usterka(uid), &ok).trimmed();
    if (!ok || opis.isEmpty()) return;
    QString blad;
    if (!m_wypozyczalnia.zaplecze().dodajWpis(uid, "usterka", opis, &blad)) QMessageBox::warning(this, windowTitle(), blad);
    pokaz();
}

void OknoSerwisu::napraw()
{
    const QString uid = zaznaczona(m_usterki);
    if (uid.isEmpty()) return;
    bool ok = false;
    const QString opis = QInputDialog::getText(this, "Naprawione", "Co zrobiono? (można zostawić puste)", QLineEdit::Normal, {}, &ok);
    if (!ok) return;
    QString blad;
    if (!m_wypozyczalnia.zmienStan(uid, StanSprzetu::Dostepny, &blad)
        || !m_wypozyczalnia.zaplecze().dodajWpis(uid, "naprawa", opis, &blad)) {
        QMessageBox::warning(this, windowTitle(), blad);
        return;
    }
    pokaz();
    emit naprawiono(uid);
}

void OknoSerwisu::przeglad()
{
    QStringList uidy;
    for (const QModelIndex& wiersz : m_przeglady->selectionModel()->selectedRows()) uidy << m_przeglady->item(wiersz.row(), 0)->text();
    for (const QString& uid : std::as_const(uidy)) {
        QString blad;
        if (!m_wypozyczalnia.zaplecze().dodajWpis(uid, "przeglad", "ostrzenie i smarowanie", &blad)) {
            QMessageBox::warning(this, windowTitle(), blad);
            break;
        }
    }
    pokaz();
}
