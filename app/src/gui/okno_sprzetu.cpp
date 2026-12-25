#include "gui/okno_sprzetu.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

#include "logika/wypozyczalnia.h"

namespace {

// Co wpisać dla każdego typu
struct Wzor {
    const char* cecha;   // nazwa w sprzet.txt
    const char* opis;
    const char* przyklad;
};

Wzor wzor(const QString& typ)
{
    if (typ == "buty") return {"rozmiar", "Rozmiar:", "42"};
    if (typ == "kask") return {"rozmiar", "Rozmiar:", "M"};
    if (typ == "snowboard") return {"dlugosc", "Długość w cm:", "155"};
    if (typ == "kijki") return {"dlugosc", "Długość w cm:", "120"};
    return {"dlugosc", "Długość w cm:", "170"};
}

}  // namespace

OknoSprzetu::OknoSprzetu(Wypozyczalnia& wypozyczalnia, const QString& uid, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(uid);
    setWindowTitle(sztuka ? "Dane sprzętu" : "Nowy sprzęt");
    m_uid = new QLineEdit(uid);
    m_uid->setPlaceholderText("zeskanuj naklejkę albo wpisz, np. 6CB3DC42");
    m_typ = new QComboBox;
    m_typ->addItems(m_wypozyczalnia.cennik().typy());
    m_nazwa = new QLineEdit;
    m_opisRozmiaru = new QLabel;
    m_rozmiar = new QLineEdit;
    m_opisDin = new QLabel("DIN wiązań:");
    m_din = new QLineEdit;
    m_din->setPlaceholderText("np. 8");
    if (sztuka) {
        m_poprawiany = sztuka->uid();
        m_typ->setCurrentText(sztuka->typ());
        m_nazwa->setText(sztuka->nazwa());
        for (const QString& cecha : sztuka->cechyTekst().split(',')) {
            (cecha.startsWith("din=") ? m_din : m_rozmiar)->setText(cecha.section('=', 1));
        }
    }
    odswiezPola();
    connect(m_typ, &QComboBox::currentIndexChanged, this, &OknoSprzetu::odswiezPola);

    m_seria = new QCheckBox("Kilka takich samych: każdy skan od razu dodaje następną sztukę");
    m_seria->setVisible(!sztuka);
    m_wynik = new QLabel;
    m_wynik->hide();

    m_przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* uklad = new QFormLayout(this);
    uklad->addRow("UID naklejki:", m_uid);
    if (sztuka) uklad->addRow(new QLabel("Zniszczona naklejka? Przyklej nową i przyłóż ją teraz do czytnika."));
    uklad->addRow("Typ:", m_typ);
    uklad->addRow("Nazwa:", m_nazwa);
    uklad->addRow(m_opisRozmiaru, m_rozmiar);
    uklad->addRow(m_opisDin, m_din);
    if (!sztuka) uklad->addRow(m_seria);
    uklad->addRow(m_wynik);
    uklad->addRow(m_przyciski);
    if (!uid.isEmpty()) m_nazwa->setFocus();
    connect(m_przyciski, &QDialogButtonBox::accepted, this, &OknoSprzetu::zapisz);
    connect(m_przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString OknoSprzetu::uid() const
{
    return m_uid->text().trimmed().toUpper();
}

QStringList OknoSprzetu::dodane() const
{
    return m_dodane;
}

void OknoSprzetu::odswiezPola()
{
    const Wzor w = wzor(m_typ->currentText());
    m_opisRozmiaru->setText(w.opis);
    m_rozmiar->setPlaceholderText(QString("np. ") + w.przyklad);
    const bool narty = m_typ->currentText() == "narty";
    m_opisDin->setVisible(narty);
    m_din->setVisible(narty);
}

QString OknoSprzetu::cechy() const
{
    const QString typ = m_typ->currentText();
    QString wynik = QString("%1=%2").arg(wzor(typ).cecha, m_rozmiar->text().trimmed());
    if (typ == "narty") wynik += ",din=" + m_din->text().trimmed().replace(',', '.');
    return wynik;
}

bool OknoSprzetu::przyjmijSkan(const QString& uid)
{
    m_uid->setText(uid);
    if (m_seria->isChecked()) zapisz();
    return true;
}

bool OknoSprzetu::dodajAlboPopraw(QString* blad)
{
    const QString typ = m_typ->currentText();
    // Fabryka tworzy właściwą klasę pochodną, a ta sama odczytuje swoje cechy
    std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, uid(), m_nazwa->text().trimmed());
    if (!sztuka) {
        *blad = "Wybierz typ sprzętu.";
        return false;
    }
    if (!sztuka->ustawCechy(cechy())) {
        const Wzor w = wzor(typ);
        *blad = QString("Sprawdź pole „%1”, np. %2").arg(QString(w.opis).remove(':'), w.przyklad)
              + (typ == "narty" ? ", i DIN od 0,5 do 20." : ".");
        return false;
    }
    return m_poprawiany.isEmpty() ? m_wypozyczalnia.dodajSprzet(std::move(sztuka), blad)
                                  : m_wypozyczalnia.zmienSprzet(m_poprawiany, std::move(sztuka), blad);
}

void OknoSprzetu::zapisz()
{
    const bool seria = m_seria->isChecked();
    if (seria && uid().isEmpty() && !m_dodane.isEmpty()) {   // OK na koniec serii
        accept();
        return;
    }
    QString blad;
    const bool zapisane = dodajAlboPopraw(&blad);
    if (zapisane && m_poprawiany.isEmpty()) m_dodane << uid();
    if (!seria) {
        if (zapisane) {
            accept();
        } else {
            QMessageBox::warning(this, windowTitle(), blad);
        }
        return;
    }
    // W serii bez okienek, bo następny skan trafiłby w próżnię
    m_wynik->setText(zapisane ? QString("Dodano: %1 szt. Zeskanuj następną naklejkę albo naciśnij OK.").arg(m_dodane.size())
                              : "Nie dodano: " + blad);
    m_wynik->setStyleSheet(zapisane ? "color: #1a7f37; font-weight: bold;" : "color: #cf222e; font-weight: bold;");
    m_wynik->show();
    if (zapisane) {
        m_uid->clear();
        m_przyciski->button(QDialogButtonBox::Cancel)->setText("Zamknij");
    } else {
        QApplication::beep();
    }
}
