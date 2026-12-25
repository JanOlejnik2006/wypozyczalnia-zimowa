#include "gui/oplata_uszkodzenia.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>

#include "gui/kwota.h"
#include "model/sprzet.h"

OknoOplaty::OknoOplaty(const Sprzet& sztuka, const Cennik& cennik, double zCennika, QWidget* rodzic) : QDialog(rodzic)
{
    setWindowTitle("Uszkodzony sprzęt");
    setMinimumWidth(460);
    m_usterka = new QComboBox;
    m_usterka->setEditable(true);
    m_usterka->lineEdit()->setPlaceholderText("wybierz z listy albo wpisz");
    for (const Cennik::Naprawa& naprawa : cennik.naprawy()) {
        if (naprawa.typ == sztuka.typ()) m_usterka->addItem(naprawa.nazwa, qMin(naprawa.kwota, zCennika));
    }
    m_usterka->setCurrentIndex(-1);
    m_kwota = new QDoubleSpinBox;
    m_kwota->setRange(0.0, zCennika);
    m_kwota->setDecimals(2);
    m_kwota->setSuffix(" zł");
    m_kwota->setLocale(QLocale(QLocale::Polish, QLocale::Poland));
    m_kwota->setValue(zCennika);

    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* uklad = new QFormLayout(this);
    uklad->addRow(new QLabel("<b>" + sztuka.nazwa().toHtmlEscaped() + "</b>"));
    uklad->addRow("Co się zepsuło:", m_usterka);
    uklad->addRow("Ile zapłaci klient:", m_kwota);
    uklad->addRow(new QLabel("Najwyżej " + zl(zCennika) + " z cennika. Gdy naprawa kosztuje mniej, wpisz mniej."));
    uklad->addRow(przyciski);
    connect(m_usterka, &QComboBox::activated, this, [this](int i) {
        const QVariant kwota = m_usterka->itemData(i);
        if (kwota.isValid()) m_kwota->setValue(kwota.toDouble());
    });
    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

double OknoOplaty::kwota() const
{
    return m_kwota->value();
}

QString OknoOplaty::usterka() const
{
    return m_usterka->currentText().simplified();
}
