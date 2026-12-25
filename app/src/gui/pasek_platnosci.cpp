#include "gui/pasek_platnosci.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>

#include "gui/kwota.h"

PasekPlatnosci::PasekPlatnosci(QWidget* rodzic) : QWidget(rodzic)
{
    m_forma = new QComboBox;
    m_forma->addItems({"Gotówka", "Karta"});   // kolejność jak w FormaPlatnosci
    m_opisDal = new QLabel("Klient dał:");
    m_dal = new QDoubleSpinBox;
    m_dal->setRange(0.0, 99999.0);
    m_dal->setDecimals(2);
    m_dal->setSuffix(" zł");
    m_dal->setSpecialValueText("–");
    m_dal->setLocale(QLocale(QLocale::Polish, QLocale::Poland));
    m_reszta = new QLabel;

    auto* uklad = new QHBoxLayout(this);
    uklad->setContentsMargins(0, 0, 0, 0);
    uklad->addWidget(new QLabel("Płatność:"));
    uklad->addWidget(m_forma);
    uklad->addSpacing(12);
    uklad->addWidget(m_opisDal);
    uklad->addWidget(m_dal);
    uklad->addWidget(m_reszta);
    uklad->addStretch();

    connect(m_forma, &QComboBox::currentIndexChanged, this, &PasekPlatnosci::przelicz);
    connect(m_dal, &QDoubleSpinBox::valueChanged, this, &PasekPlatnosci::przelicz);
    przelicz();
}

void PasekPlatnosci::ustawKwote(double kwota)
{
    m_kwota = kwota;
    przelicz();
}

FormaPlatnosci PasekPlatnosci::forma() const
{
    return m_forma->currentIndex() == 1 ? FormaPlatnosci::Karta : FormaPlatnosci::Gotowka;
}

void PasekPlatnosci::wyczysc()
{
    m_forma->setCurrentIndex(0);
    m_dal->setValue(0.0);
}

void PasekPlatnosci::przelicz()
{
    const bool reszta = forma() == FormaPlatnosci::Gotowka && m_kwota > 0;
    m_opisDal->setVisible(reszta);
    m_dal->setVisible(reszta);
    m_reszta->setVisible(reszta && m_dal->value() > 0);
    const double roznica = m_dal->value() - m_kwota;
    m_reszta->setText(roznica > -0.005 ? "<b style='color:#1a7f37; font-size:16px'>Reszta: " + zl(qAbs(roznica)) + "</b>"
                                       : "<b style='color:#cf222e'>Brakuje: " + zl(-roznica) + "</b>");
}
