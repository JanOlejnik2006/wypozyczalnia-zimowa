#include "gui/okno_klienta.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>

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
    m_grupa = new QCheckBox("Szkoła, firma albo grupa – jedna umowa na wszystkich");
    m_opiekun = new QLineEdit;
    m_opiekun->setPlaceholderText("kto odbiera i odpowiada za sprzęt");
    m_wzrost = new QSpinBox;
    m_wzrost->setRange(0, 230);
    m_wzrost->setSuffix(" cm");
    m_wzrost->setSpecialValueText("–");
    m_but = new QLineEdit;
    m_but->setPlaceholderText("np. 43 albo 42.5");
    m_din = new QLineEdit;
    m_din->setPlaceholderText("wpisuje serwisant");
    if (klient) {
        const Klient::Dodatki& d = klient->dodatki();
        m_grupa->setChecked(klient->grupa());
        m_opiekun->setText(d.opiekun);
        m_wzrost->setValue(d.wzrost);
        m_but->setText(d.but);
        m_din->setText(d.din);
        m_imie->setText(klient->imie());
        m_nazwisko->setText(klient->nazwisko());
        m_telefon->setText(klient->telefon());
    }

    auto* uklad = new QFormLayout(this);
    m_uklad = uklad;
    uklad->addRow(m_grupa);
    uklad->addRow("Imię:", m_imie);
    uklad->addRow("Nazwisko:", m_nazwisko);
    uklad->addRow("Telefon:", m_telefon);
    uklad->addRow("Opiekun:", m_opiekun);
    uklad->addRow("Wzrost (jeśli chce):", m_wzrost);
    uklad->addRow("Rozmiar buta:", m_but);
    uklad->addRow("Ustawienie wiązań (DIN):", m_din);
    if (klient && !klient->konto().isEmpty()) {
        auto* konto = new QLabel("Klient ma konto na stronie. Niech poprawi dane także tam, bo przy następnej rezerwacji\n"
                                 "program weźmie je z konta.");
        uklad->addRow(konto);
    }
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    uklad->addRow(przyciski);
    connect(m_grupa, &QCheckBox::toggled, this, &OknoKlienta::pokazPola);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoKlienta::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pokazPola();
}

void OknoKlienta::pokazPola()
{
    const bool grupa = m_grupa->isChecked();
    m_uklad->setRowVisible(m_imie, !grupa);
    m_uklad->setRowVisible(m_opiekun, grupa);
    for (QWidget* pole : {static_cast<QWidget*>(m_wzrost), static_cast<QWidget*>(m_but), static_cast<QWidget*>(m_din)}) {
        m_uklad->setRowVisible(pole, !grupa);
    }
    qobject_cast<QLabel*>(m_uklad->labelForField(m_nazwisko))->setText(grupa ? "Nazwa grupy:" : "Nazwisko:");
    adjustSize();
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
    const bool grupa = m_grupa->isChecked();
    if (grupa && m_opiekun->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, windowTitle(), "podaj opiekuna grupy");
        return;
    }
    const Klient::Dodatki dodatki = grupa ? Klient::Dodatki{0, QString(), QString(), m_opiekun->text()}
                                          : Klient::Dodatki{m_wzrost->value(), m_but->text().replace(',', '.'), m_din->text(), QString()};
    const QString imie = grupa ? QString() : m_imie->text();
    QString blad;
    const bool zapisane = m_idKlienta.isEmpty()
        ? m_wypozyczalnia.dodajKlienta(imie, m_nazwisko->text(), m_telefon->text(), &m_idKlienta, &blad, dodatki)
        : m_wypozyczalnia.zmienKlienta(m_idKlienta, imie, m_nazwisko->text(), m_telefon->text(), &blad, &dodatki);
    if (zapisane) {
        accept();
    } else {
        QMessageBox::warning(this, windowTitle(), blad);
    }
}
