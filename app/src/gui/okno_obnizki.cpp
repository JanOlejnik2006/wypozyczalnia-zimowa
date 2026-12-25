#include "gui/okno_obnizki.h"

#include <cmath>
#include <iterator>

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "gui/kwota.h"

OknoObnizki::OknoObnizki(const QString& tytul, const QString& opis, double najwyzej, double domyslna, QWidget* rodzic)
    : QDialog(rodzic), m_najwyzej(najwyzej)
{
    setWindowTitle(tytul);
    auto* tekst = new QLabel(opis + "\nWedług cennika: " + zl(najwyzej));
    m_kwota = new QDoubleSpinBox;
    m_kwota->setLocale(QLocale(QLocale::Polish, QLocale::Poland));
    m_kwota->setRange(0.0, najwyzej);
    m_kwota->setSuffix(" zł");
    m_kwota->setValue(domyslna);
    m_powod = new QLineEdit;
    m_powod->setMaxLength(100);
    m_powod->setPlaceholderText("np. zamknięta droga, wyciąg stał");

    auto* przyciski = new QDialogButtonBox;
    m_zatwierdz = przyciski->addButton("Zatwierdź", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->addRow(tekst);
    uklad->addRow("Klient zapłaci:", m_kwota);
    uklad->addRow("Powód obniżki:", m_powod);
    uklad->addRow(przyciski);

    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_kwota, &QDoubleSpinBox::valueChanged, this, &OknoObnizki::sprawdz);
    connect(m_powod, &QLineEdit::textChanged, this, &OknoObnizki::sprawdz);
    sprawdz();
}

double OknoObnizki::kwota() const
{
    return m_kwota->value();
}

QString OknoObnizki::powod() const
{
    return m_kwota->value() < m_najwyzej - 0.005 ? m_powod->text().simplified() : QString();
}

void OknoObnizki::sprawdz()
{
    // Niższa kwota bez powodu byłaby później nie do wyjaśnienia
    const bool nizsza = m_kwota->value() < m_najwyzej - 0.005;
    m_powod->setEnabled(nizsza);
    m_zatwierdz->setEnabled(!nizsza || !m_powod->text().simplified().isEmpty());
}

QMap<QString, double> OknoObnizki::podziel(const QMap<QString, double>& zCennika, double kwota)
{
    double suma = 0.0;
    for (const double stawka : zCennika) suma += stawka;
    QMap<QString, double> wynik;
    double zostalo = kwota;
    for (auto stawka = zCennika.begin(); stawka != zCennika.end(); ++stawka) {
        const bool ostatnia = std::next(stawka) == zCennika.end();
        const double czesc = suma > 0 ? *stawka * kwota / suma : 0.0;
        wynik[stawka.key()] = std::round((ostatnia ? zostalo : czesc) * 100.0) / 100.0;
        zostalo -= wynik[stawka.key()];
    }
    return wynik;
}
