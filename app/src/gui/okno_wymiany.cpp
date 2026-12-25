#include "gui/okno_wymiany.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "logika/wypozyczalnia.h"

OknoWymiany::OknoWymiany(const Wypozyczalnia& wypozyczalnia, const QString& uidStarej, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Wymiana sprzętu");
    setMinimumSize(520, 420);
    const Sprzet* stara = wypozyczalnia.znajdzSprzet(uidStarej);
    m_typ = stara ? stara->typ() : QString();

    auto* opis = new QLabel(stara ? QString("Klient oddaje: <b>%1</b> (%2)<br>Zeskanuj sztukę, którą dostanie, albo wybierz ją z listy. "
                                            "Cena i kaucja się nie zmienią.")
                                        .arg(stara->nazwa().toHtmlEscaped(), stara->opisCech().toHtmlEscaped())
                                  : QString());
    opis->setWordWrap(true);
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj, np. 43");
    m_szukaj->setClearButtonEnabled(true);
    m_wolne = new QListWidget;
    m_niesprawna = new QCheckBox("Oddawany sprzęt jest niesprawny, odłóż go do serwisu (klient nic nie płaci)");

    auto* przyciski = new QDialogButtonBox;
    m_wymien = przyciski->addButton("Wymień", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(opis);
    uklad->addWidget(m_szukaj);
    uklad->addWidget(m_wolne, 1);
    uklad->addWidget(m_niesprawna);
    uklad->addWidget(przyciski);

    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_szukaj, &QLineEdit::textChanged, this, &OknoWymiany::pokazWolne);
    connect(m_wolne, &QListWidget::itemSelectionChanged, this, [this] { m_wymien->setEnabled(!uidNowej().isEmpty()); });
    connect(m_wolne, &QListWidget::itemDoubleClicked, this, [this] { if (!uidNowej().isEmpty()) accept(); });
    pokazWolne();
}

QString OknoWymiany::uidNowej() const
{
    const QList<QListWidgetItem*> wybrane = m_wolne->selectedItems();
    return wybrane.isEmpty() ? QString() : wybrane.first()->data(Qt::UserRole).toString();
}

bool OknoWymiany::niesprawna() const
{
    return m_niesprawna->isChecked();
}

bool OknoWymiany::przyjmijSkan(const QString& uid)
{
    m_szukaj->clear();
    for (int i = 0; i < m_wolne->count(); ++i) {
        if (m_wolne->item(i)->data(Qt::UserRole).toString() == uid) {
            m_wolne->setCurrentRow(i);
            return true;
        }
    }
    return false;
}

void OknoWymiany::pokazWolne()
{
    m_wolne->clear();
    const QString fraza = m_szukaj->text().trimmed();
    for (const std::unique_ptr<Sprzet>& sztuka : m_wypozyczalnia.sprzet()) {
        if (sztuka->typ() != m_typ || !m_wypozyczalnia.sprzetDoWypozyczenia(sztuka->uid())) continue;
        const QString opis = sztuka->nazwa() + "  ·  " + sztuka->opisCech() + "  ·  " + sztuka->uid();
        if (!opis.contains(fraza, Qt::CaseInsensitive)) continue;
        auto* pozycja = new QListWidgetItem(opis, m_wolne);
        pozycja->setData(Qt::UserRole, sztuka->uid());
    }
    if (m_wolne->count() == 0) {
        auto* brak = new QListWidgetItem("Nie ma wolnych sztuk tego rodzaju", m_wolne);
        brak->setFlags(Qt::NoItemFlags);
    }
    m_wymien->setEnabled(false);
}
