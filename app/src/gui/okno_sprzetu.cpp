#include "gui/okno_sprzetu.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>

#include "logika/wypozyczalnia.h"

namespace {

// Wzór cech w pliku dla każdego typu – podpowiedź przy dodawaniu
QString wzorCech(const QString& typ)
{
    if (typ == "narty") return "dlugosc=170,din=8";
    if (typ == "snowboard") return "dlugosc=155";
    if (typ == "buty") return "rozmiar=42";
    if (typ == "kask") return "rozmiar=M";
    if (typ == "kijki") return "dlugosc=120";
    return QString();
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
    m_cechy = new QLineEdit;
    const auto podpowiedz = [this] { m_cechy->setPlaceholderText("np. " + wzorCech(m_typ->currentText())); };
    podpowiedz();
    connect(m_typ, &QComboBox::currentIndexChanged, this, podpowiedz);
    if (sztuka) {
        m_poprawiany = sztuka->uid();
        m_typ->setCurrentText(sztuka->typ());
        m_nazwa->setText(sztuka->nazwa());
        m_cechy->setText(sztuka->cechyTekst());
    }

    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* uklad = new QFormLayout(this);
    uklad->addRow("UID naklejki:", m_uid);
    if (sztuka) uklad->addRow(new QLabel("Zniszczona naklejka? Przyklej nową i przyłóż ją teraz do czytnika."));
    uklad->addRow("Typ:", m_typ);
    uklad->addRow("Nazwa:", m_nazwa);
    uklad->addRow("Cechy:", m_cechy);
    uklad->addRow(przyciski);
    if (!uid.isEmpty()) m_nazwa->setFocus();
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoSprzetu::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString OknoSprzetu::uid() const
{
    return m_uid->text().trimmed().toUpper();
}

bool OknoSprzetu::przyjmijSkan(const QString& uid)
{
    m_uid->setText(uid);
    return true;
}

void OknoSprzetu::zapisz()
{
    const QString typ = m_typ->currentText();
    // Fabryka tworzy właściwą klasę pochodną, a ta sama odczytuje swoje cechy
    std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(typ, uid(), m_nazwa->text().trimmed());
    QString blad;
    if (!sztuka) {
        blad = "Wybierz typ sprzętu.";
    } else if (!sztuka->ustawCechy(m_cechy->text().trimmed())) {
        blad = "Złe cechy. Wzór dla typu " + typ + ": " + wzorCech(typ);
    } else if (m_poprawiany.isEmpty() ? m_wypozyczalnia.dodajSprzet(std::move(sztuka), &blad)
                                      : m_wypozyczalnia.zmienSprzet(m_poprawiany, std::move(sztuka), &blad)) {
        accept();
        return;
    }
    QMessageBox::warning(this, windowTitle(), blad);
}
