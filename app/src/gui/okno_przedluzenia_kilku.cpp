#include "gui/okno_przedluzenia_kilku.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/pasek_platnosci.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

OknoPrzedluzeniaKilku::OknoPrzedluzeniaKilku(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Przedłużenie kilku wypożyczeń");
    resize(760, 520);
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko, telefon albo numer. Zaznaczone zostają.");
    m_szukaj->setClearButtonEnabled(true);
    m_tabela = nowaTabela({"Klient", "Wypożyczenie", "Teraz do", "Sztuk", "Dopłata"}, 0);
    m_dni = new QSpinBox;
    m_dni->setRange(1, 30);
    m_doplata = new QLabel;
    m_platnosc = new PasekPlatnosci;
    auto* dni = new QHBoxLayout;
    dni->addWidget(new QLabel("O ile dni:"));
    dni->addWidget(m_dni);
    dni->addWidget(m_doplata, 1);
    auto* przyciski = new QDialogButtonBox;
    m_przedluz = przyciski->addButton("Przedłuż zaznaczone", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_szukaj);
    uklad->addWidget(m_tabela, 1);
    uklad->addLayout(dni);
    uklad->addWidget(m_platnosc);
    uklad->addWidget(przyciski);

    connect(m_szukaj, &QLineEdit::textChanged, this, &OknoPrzedluzeniaKilku::pokazListe);
    connect(m_dni, &QSpinBox::valueChanged, this, &OknoPrzedluzeniaKilku::pokazListe);
    connect(m_tabela, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* pole) {
        if (pole->column() != 0) return;
        const QString id = pole->data(Qt::UserRole).toString();
        pole->checkState() == Qt::Checked ? void(m_wybrane.insert(id)) : void(m_wybrane.remove(id));
        przelicz();
    });
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoPrzedluzeniaKilku::przedluz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pokazListe();
}

int OknoPrzedluzeniaKilku::przedluzone() const
{
    return m_przedluzone;
}

void OknoPrzedluzeniaKilku::pokazListe()
{
    const QSignalBlocker cisza(m_tabela);
    m_tabela->setRowCount(0);
    for (const Wypozyczenie* w : m_wypozyczalnia.szukajOtwartych(m_szukaj->text())) {
        if (w->godziny() > 0) continue;
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        dodajWiersz(m_tabela, {klient ? klient->pelneNazwisko() : w->idKlienta(), w->id(), w->opisTerminu(),
                               QString::number(w->liczbaNiezwroconych()), zl(m_wypozyczalnia.kosztPrzedluzenia(w->id(), m_dni->value()))},
                    w->id());
        QTableWidgetItem* pole = m_tabela->item(m_tabela->rowCount() - 1, 0);
        pole->setFlags(pole->flags() | Qt::ItemIsUserCheckable);
        pole->setCheckState(m_wybrane.contains(w->id()) ? Qt::Checked : Qt::Unchecked);
    }
    przelicz();
}

void OknoPrzedluzeniaKilku::przelicz()
{
    double suma = 0.0;
    for (const QString& id : std::as_const(m_wybrane)) suma += m_wypozyczalnia.kosztPrzedluzenia(id, m_dni->value());
    m_doplata->setText(QString("Zaznaczone: <b>%1</b>, dopłata razem: <b style='font-size:16px'>%2</b>").arg(m_wybrane.size()).arg(zl(suma)));
    m_platnosc->ustawKwote(suma);
    m_przedluz->setEnabled(!m_wybrane.isEmpty());
}

void OknoPrzedluzeniaKilku::przedluz()
{
    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, QString("przedłużenie %1 wypożyczeń").arg(m_wybrane.size()));
    for (const QString& id : std::as_const(m_wybrane)) {
        double doplata = 0.0;
        QString blad;
        if (!m_wypozyczalnia.przedluz(id, m_dni->value(), &doplata, &blad)
            || !m_wypozyczalnia.dodajPlatnosc(id, doplata, m_platnosc->forma(), "przedłużenie", &blad)) {
            QMessageBox::warning(this, windowTitle(), QString("Przedłużono %1, potem błąd przy %2:\n%3").arg(m_przedluzone).arg(id, blad));
            break;
        }
        ++m_przedluzone;
    }
    accept();
}
