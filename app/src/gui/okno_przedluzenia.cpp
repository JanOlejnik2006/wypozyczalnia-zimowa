#include "gui/okno_przedluzenia.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>

#include "gui/kwota.h"
#include "gui/pasek_platnosci.h"
#include "logika/wypozyczalnia.h"

OknoPrzedluzenia::OknoPrzedluzenia(const Wypozyczalnia& wypozyczalnia, const QString& idWypozyczenia, int najwiecej,
                                   QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_id(idWypozyczenia)
{
    setWindowTitle("Przedłużenie " + idWypozyczenia);
    setMinimumWidth(420);
    const Wypozyczenie* w = wypozyczalnia.znajdzWypozyczenie(idWypozyczenia);
    m_ile = new QSpinBox;
    m_ile->setRange(1, najwiecej);
    m_termin = new QLabel;
    m_doplata = new QLabel;
    m_platnosc = new PasekPlatnosci;
    m_rezerwacje = new QLabel;
    m_rezerwacje->setWordWrap(true);
    m_rezerwacje->setStyleSheet("color: #bc4c00; font-weight: bold;");

    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Przedłuż", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->addRow("Teraz do:", new QLabel(w->opisTerminu()));
    uklad->addRow(w->godziny() > 0 ? "O ile godzin:" : "O ile dni:", m_ile);
    uklad->addRow("Nowy termin:", m_termin);
    uklad->addRow("Dopłata klienta:", m_doplata);
    uklad->addRow(m_platnosc);
    uklad->addRow(m_rezerwacje);
    uklad->addRow(przyciski);

    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ile, &QSpinBox::valueChanged, this, &OknoPrzedluzenia::przelicz);
    przelicz();
}

int OknoPrzedluzenia::ile() const
{
    return m_ile->value();
}

FormaPlatnosci OknoPrzedluzenia::forma() const
{
    return m_platnosc->forma();
}

void OknoPrzedluzenia::przelicz()
{
    // Szukane za każdym razem: serwer mógł w międzyczasie zmienić listę wypożyczeń
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_id);
    if (!w) return;
    const bool godziny = w->godziny() > 0;
    const QDateTime termin = godziny ? w->termin().addSecs(m_ile->value() * 3600) : w->termin().addDays(m_ile->value());
    m_termin->setText("<b>" + termin.toString(godziny ? "dd.MM.yyyy HH:mm" : "dd.MM.yyyy") + "</b>");
    const double doplata = m_wypozyczalnia.kosztPrzedluzenia(m_id, m_ile->value());
    m_doplata->setText("<b style='font-size:16px'>" + zl(doplata) + "</b>");
    m_platnosc->ustawKwote(doplata);

    QStringList wydane;
    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (!p.zwrocona()) wydane << p.uid();
    }
    const QStringList zagrozone = m_wypozyczalnia.zagrozoneRezerwacje(wydane, termin.date());
    m_rezerwacje->setText("Uwaga: ten sprzęt jest potrzebny do rezerwacji " + zagrozone.join(", "));
    m_rezerwacje->setVisible(!zagrozone.isEmpty());
    adjustSize();
}
