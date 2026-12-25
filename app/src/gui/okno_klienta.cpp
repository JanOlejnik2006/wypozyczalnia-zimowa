#include "gui/okno_klienta.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>

#include "logika/wypozyczalnia.h"

OknoKlienta::OknoKlienta(Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_idKlienta(idKlienta)
{
    const Klient* klient = wypozyczalnia.znajdzKlienta(idKlienta);
    setWindowTitle(klient ? "Dane klienta" : "Nowy klient");
    m_imie = new QLineEdit;
    m_nazwisko = new QLineEdit;
    m_telefon = new QLineEdit;
    m_telefon->setPlaceholderText("np. 600100200");
    if (klient) {
        m_imie->setText(klient->imie());
        m_nazwisko->setText(klient->nazwisko());
        m_telefon->setText(klient->telefon());
    }

    auto* uklad = new QFormLayout(this);
    uklad->addRow("Imię:", m_imie);
    uklad->addRow("Nazwisko:", m_nazwisko);
    uklad->addRow("Telefon:", m_telefon);
    if (klient && !klient->konto().isEmpty()) {
        auto* konto = new QLabel("Klient ma konto na stronie. Niech poprawi dane także tam, bo przy następnej rezerwacji\n"
                                 "program weźmie je z konta.");
        uklad->addRow(konto);
    }
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoKlienta::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString OknoKlienta::idKlienta() const
{
    return m_idKlienta;
}

bool OknoKlienta::istnial() const
{
    return m_istnial;
}

void OknoKlienta::zapisz()
{
    if (m_idKlienta.isEmpty()) {
        if (const Klient* znany = m_wypozyczalnia.takiSamKlient(m_nazwisko->text(), m_telefon->text())) {
            const QString id = znany->id();
            const auto odpowiedz = QMessageBox::question(
                this, windowTitle(), QString("%1, tel. %2, jest już na liście (%3). Wybrać tego klienta?\n\n„Nie” doda nową osobę.")
                                         .arg(znany->pelneNazwisko(), znany->telefon(), id),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (odpowiedz == QMessageBox::Cancel) return;
            if (odpowiedz == QMessageBox::Yes) {
                m_idKlienta = id;
                m_istnial = true;
                accept();
                return;
            }
        }
    }
    QString blad;
    const bool zapisane = m_idKlienta.isEmpty()
        ? m_wypozyczalnia.dodajKlienta(m_imie->text(), m_nazwisko->text(), m_telefon->text(), &m_idKlienta, &blad)
        : m_wypozyczalnia.zmienKlienta(m_idKlienta, m_imie->text(), m_nazwisko->text(), m_telefon->text(), &blad);
    if (zapisane) {
        accept();
    } else {
        QMessageBox::warning(this, windowTitle(), blad);
    }
}
