#include "gui/okno_zamkniecia.h"

#include <cmath>

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>

#include "gui/kwota.h"
#include "logika/zaplecze.h"

OknoZamkniecia::OknoZamkniecia(Zaplecze& zaplecze, QWidget* rodzic)
    : QDialog(rodzic), m_zaplecze(zaplecze)
{
    setWindowTitle("Zamknięcie dnia");
    setMinimumWidth(420);
    const Zaplecze::Kasa kasa = zaplecze.doZamkniecia();
    m_gotowka = kasa.gotowka;
    m_naStart = new QDoubleSpinBox;
    m_jest = new QDoubleSpinBox;
    for (QDoubleSpinBox* pole : {m_naStart, m_jest}) {
        pole->setRange(0.0, 999999.0);
        pole->setDecimals(2);
        pole->setSuffix(" zł");
    }
    m_naStart->setValue(kasa.naStart);
    m_powinno = new QLabel;
    m_roznica = new QLabel;
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zamknij dzień", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->addRow("Od poprzedniego zamknięcia:", new QLabel(zaplecze.zamkniecia().empty()
                                                               ? QString("pierwsze zamknięcie")
                                                               : zaplecze.zamkniecia().back().czas.toString("dd.MM.yyyy HH:mm")));
    uklad->addRow("Płatności kartą:", new QLabel(zl(kasa.karta)));
    uklad->addRow("Gotówka, przyjęta minus oddana:", new QLabel(zl(kasa.gotowka)));
    uklad->addRow("Było w kasie na start:", m_naStart);
    uklad->addRow("Powinno być w kasie:", m_powinno);
    uklad->addRow("Policzone w kasie:", m_jest);
    uklad->addRow("Różnica:", m_roznica);
    uklad->addRow(przyciski);
    connect(m_naStart, &QDoubleSpinBox::valueChanged, this, &OknoZamkniecia::przelicz);
    connect(m_jest, &QDoubleSpinBox::valueChanged, this, &OknoZamkniecia::przelicz);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoZamkniecia::zamknij);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    przelicz();
    m_jest->setFocus();
    m_jest->selectAll();
}

void OknoZamkniecia::przelicz()
{
    const double powinno = m_naStart->value() + m_gotowka;
    const double roznica = m_jest->value() - powinno;
    const bool zgadzaSie = std::abs(roznica) < 0.005;
    m_powinno->setText("<b>" + zl(powinno) + "</b>");
    m_roznica->setText(QString("<b style='color:%1'>%2</b>")
                           .arg(zgadzaSie ? "#1a7f37" : "#cf222e",
                                zgadzaSie ? "zgadza się" : (roznica > 0 ? "za dużo o " : "brakuje ") + zl(std::abs(roznica))));
}

void OknoZamkniecia::zamknij()
{
    QString blad;
    if (!m_zaplecze.zamknijDzien(m_naStart->value(), m_jest->value(), &blad)) {
        QMessageBox::warning(this, windowTitle(), "Nie zapisano: " + blad);
        return;
    }
    accept();
}
