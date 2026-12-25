#include "gui/okno_logowania.h"

#include <algorithm>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace {

const char* KOLOR_BLAD = "#cf222e";

}  // namespace

OknoLogowania::OknoLogowania(const std::vector<Pracownik>& pracownicy, const QString& zaznaczony, QWidget* rodzic,
                             Rodzaj rodzaj)
    : QDialog(rodzic), m_pracownicy(pracownicy), m_rodzaj(rodzaj)
{
    setWindowTitle(rodzaj == Rodzaj::Blokada ? "Program zablokowany" : "Logowanie pracownika");
    setMinimumWidth(360);

    m_lista = new QComboBox;
    for (const Pracownik& p : m_pracownicy) {
        m_lista->addItem(p.pelneNazwisko() + " (" + p.login() + ")", p.login());
    }
    m_lista->setCurrentIndex(std::max(0, m_lista->findData(zaznaczony)));

    m_pin = new QLineEdit;
    m_pin->setEchoMode(QLineEdit::Password);
    m_blad = new QLabel;
    m_blad->setStyleSheet(QString("color: %1;").arg(KOLOR_BLAD));

    auto* przyciski = new QDialogButtonBox;
    QPushButton* zaloguj = przyciski->addButton("Zaloguj", QDialogButtonBox::AcceptRole);
    zaloguj->setDefault(true);
    przyciski->addButton(rodzaj == Rodzaj::Blokada ? "Zamknij program" : "Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    uklad->addRow("Pracownik:", m_lista);
    uklad->addRow("PIN:", m_pin);
    uklad->addRow(m_blad);
    uklad->addRow(przyciski);
    m_pin->setFocus();

    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoLogowania::zaloguj);
    connect(przyciski, &QDialogButtonBox::rejected, this, [this] { done(QDialog::Rejected); });
    connect(m_lista, &QComboBox::currentIndexChanged, this, [this] {
        m_pin->clear();
        m_blad->clear();
        m_pin->setFocus();
    });
}

const Pracownik& OknoLogowania::pracownik() const
{
    return m_pracownicy.at(static_cast<std::size_t>(m_lista->currentIndex()));
}

void OknoLogowania::reject()
{
    if (m_rodzaj != Rodzaj::Blokada) QDialog::reject();
}

void OknoLogowania::zaloguj()
{
    // Okno zostaje otwarte, dopóki PIN jest zły
    int czyj = -1;
    int pasujacych = 0;
    for (std::size_t i = 0; i < m_pracownicy.size(); ++i) {
        if (!m_pracownicy[i].pinPoprawny(m_pin->text())) continue;
        ++pasujacych;
        czyj = int(i);
    }
    if (pasujacych == 1) m_lista->setCurrentIndex(czyj);   // zmiana wyboru czyści pole, ale PIN jest już sprawdzony
    if (pasujacych == 1 || pracownik().pinPoprawny(m_pin->text())) {
        accept();
        return;
    }
    m_blad->setText("Niepoprawny PIN");
    m_pin->selectAll();
    m_pin->setFocus();
}
