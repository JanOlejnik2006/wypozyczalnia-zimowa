#include "gui/okno_pinu.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "logika/zaplecze.h"

QCheckBox* podgladPinu(QLineEdit* pin, QLineEdit* powtorz)
{
    auto* pokaz = new QCheckBox("Pokaż PIN");
    QObject::connect(pokaz, &QCheckBox::toggled, pin, [pin, powtorz](bool widac) {
        for (QLineEdit* pole : {pin, powtorz}) pole->setEchoMode(widac ? QLineEdit::Normal : QLineEdit::Password);
    });
    return pokaz;
}

OknoPinu::OknoPinu(Zaplecze& zaplecze, const Pracownik& pracownik, const QString& dotychczasowy, QWidget* rodzic)
    : QDialog(rodzic), m_zaplecze(zaplecze), m_pracownik(pracownik)
{
    const bool pytaj = pracownik.maPin() && dotychczasowy.isEmpty();
    setWindowTitle(pracownik.maPin() ? "Zmień swój PIN" : "Ustaw własny PIN");
    setMinimumWidth(400);
    auto* opis = new QLabel(!pracownik.maPin() ? pracownik.pelneNazwisko() + ": ustaw własny PIN. Od teraz będzie potrzebny przy każdym logowaniu. Nie podawaj go nikomu, także kierownikowi."
                            : pytaj            ? pracownik.pelneNazwisko()
                                               : QString("Ten PIN jest łatwy do odgadnięcia, a kierownik ma dostęp do wszystkiego. Ustaw nowy."));
    opis->setWordWrap(true);
    m_dotychczasowy = new QLineEdit(dotychczasowy);
    m_pin = new QLineEdit;
    m_pin->setPlaceholderText("od 4 do 12 cyfr");
    m_powtorz = new QLineEdit;
    for (QLineEdit* pole : {m_dotychczasowy, m_pin, m_powtorz}) pole->setEchoMode(QLineEdit::Password);
    m_blad = new QLabel;
    m_blad->setWordWrap(true);
    m_blad->setStyleSheet("color: #cf222e;");
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zapisz", QDialogButtonBox::AcceptRole)->setDefault(true);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    uklad->addRow(opis);
    uklad->addRow("Obecny PIN:", m_dotychczasowy);
    uklad->setRowVisible(m_dotychczasowy, pytaj);
    uklad->addRow("Nowy PIN:", m_pin);
    uklad->addRow("Powtórz PIN:", m_powtorz);
    uklad->addRow(QString(), podgladPinu(m_pin, m_powtorz));
    uklad->addRow(m_blad);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoPinu::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    (pytaj ? m_dotychczasowy : m_pin)->setFocus();
}

void OknoPinu::zapisz()
{
    QString blad;
    if (m_pin->text() != m_powtorz->text()) blad = "PIN-y się różnią.";
    else if (m_zaplecze.ustawPin(m_pracownik.login(), m_dotychczasowy->text(), m_pin->text(), &blad)) accept();
    m_blad->setText(blad);
}
