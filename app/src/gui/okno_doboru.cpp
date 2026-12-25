#include "gui/okno_doboru.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/dobor.h"
#include "logika/wypozyczalnia.h"

namespace {

QDoubleSpinBox* poleMiary(double najwiecej, int miejsca, const QString& jednostka)
{
    auto* pole = new QDoubleSpinBox;
    pole->setRange(0.0, najwiecej);
    pole->setDecimals(miejsca);
    pole->setSuffix(jednostka);
    pole->setSpecialValueText("–");
    pole->setLocale(QLocale(QLocale::Polish, QLocale::Poland));
    return pole;
}

}  // namespace

OknoDoboru::OknoDoboru(Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_idKlienta(idKlienta)
{
    setWindowTitle("Dobór rozmiaru");
    resize(560, 520);
    m_co = new QComboBox;
    m_co->addItem("Narty", "narty");
    m_co->addItem("Snowboard", "snowboard");
    m_wzrost = poleMiary(230, 0, " cm");
    m_stopa = poleMiary(34, 1, " cm");
    m_stopa->setSingleStep(0.5);
    m_stopa->setToolTip("Nie trzeba, gdy klient zna rozmiar buta");
    m_but = poleMiary(52, 1, QString());
    m_but->setSingleStep(0.5);
    m_din = new QLineEdit;
    m_din->setPlaceholderText("wpisuje serwisant po ustawieniu wiązań");
    m_tabela = nowaTabela({"Rodzaj", "Pasuje", "Wolne sztuki"}, 2);
    m_tabela->setWordWrap(true);

    const Klient* klient = wypozyczalnia.znajdzKlienta(idKlienta);
    m_zapisz = new QCheckBox(klient ? "Zapamiętaj miary: " + klient->pelneNazwisko() : QString());
    m_zapisz->setVisible(klient && !klient->grupa());
    if (klient) {
        m_wzrost->setValue(klient->dodatki().wzrost);
        m_but->setValue(klient->dodatki().but.toDouble());
        m_din->setText(klient->dodatki().din);
        m_zapisz->setChecked(!klient->opisMiar().isEmpty());   // zgodził się już wcześniej
    }

    auto* pola = new QFormLayout;
    pola->addRow("Co bierze:", m_co);
    pola->addRow("Wzrost:", m_wzrost);
    pola->addRow("Długość stopy:", m_stopa);
    pola->addRow("Rozmiar buta:", m_but);
    pola->addRow("Ustawienie wiązań (DIN):", m_din);
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(pola);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_zapisz);
    uklad->addWidget(przyciski);

    connect(m_co, &QComboBox::currentIndexChanged, this, &OknoDoboru::pokaz);
    connect(m_wzrost, &QDoubleSpinBox::valueChanged, this, &OknoDoboru::pokaz);
    connect(m_stopa, &QDoubleSpinBox::valueChanged, this, [this](double cm) {
        if (cm >= 14) m_but->setValue(Dobor::butZeStopy(cm));
    });
    connect(m_but, &QDoubleSpinBox::valueChanged, this, &OknoDoboru::pokaz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &OknoDoboru::zamknij);
    pokaz();
}

void OknoDoboru::pokaz()
{
    const QString co = m_co->currentData().toString();
    const int wzrost = int(m_wzrost->value());
    m_tabela->setRowCount(0);
    const auto dodaj = [this](const QString& nazwa, const QString& rodzaj, const QString& zakres, double miara) {
        QStringList sztuki;
        for (const Sprzet* s : Dobor::wolne(m_wypozyczalnia, rodzaj, miara)) sztuki << s->nazwa();
        sztuki.removeDuplicates();
        dodajWiersz(m_tabela, {nazwa, zakres, sztuki.isEmpty() ? "nie ma wolnych" : sztuki.join("\n")});
    };
    const auto cm = [wzrost](const QString& rodzaj) {
        const auto [od, ile] = Dobor::dlugosc(rodzaj, wzrost);
        return QString("%1–%2 cm").arg(od).arg(ile);
    };
    if (wzrost >= 80) {
        dodaj(m_co->currentText(), co, cm(co), wzrost);
        if (co == "narty") dodaj("Kijki", "kijki", cm("kijki"), wzrost);
    }
    if (m_but->value() >= 20) {
        dodaj("Buty", co == "narty" ? "buty-narciarskie" : "buty-snowboardowe", QLocale(QLocale::Polish).toString(m_but->value()),
              m_but->value());
    }
    if (m_tabela->rowCount() == 0) dodajWiersz(m_tabela, {QString(), QString(), "Wpisz wzrost albo rozmiar buta"});
    m_tabela->resizeRowsToContents();
}

void OknoDoboru::zamknij()
{
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(m_idKlienta);
    if (klient && m_zapisz->isChecked()) {
        Klient::Dodatki dodatki = klient->dodatki();
        dodatki.wzrost = int(m_wzrost->value());
        dodatki.but = m_but->value() > 0 ? QString::number(m_but->value()) : QString();
        dodatki.din = m_din->text();
        QString blad;
        if (!m_wypozyczalnia.zmienKlienta(m_idKlienta, klient->imie(), klient->nazwisko(), klient->telefon(), &blad, &dodatki)) {
            QMessageBox::warning(this, windowTitle(), "Nie zapisano miar: " + blad);
        }
    }
    accept();
}
