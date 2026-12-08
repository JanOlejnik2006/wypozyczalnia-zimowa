#include "gui/ekran_wypozyczenie.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#57606a";

QString zl(double kwota)
{
    return QString::number(kwota, 'f', 2) + " zł";
}

}  // namespace

EkranWypozyczenie::EkranWypozyczenie(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    auto* gora = new QHBoxLayout;
    gora->addWidget(zbudujKlienta(), 2);
    gora->addWidget(zbudujSprzet(), 3);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora, 1);
    uklad->addWidget(zbudujPodsumowanie());

    // Zmiana daty (symulacja czasu) zmienia termin zwrotu i ostrzeżenia o przeterminowanych
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, [this] {
        wybierzKlienta();
        odswiezWycene();
    });

    szukajKlientow();
    odswiezWycene();
}

// ------------------------------------------------------------------ budowa ekranu

QWidget* EkranWypozyczenie::zbudujKlienta()
{
    auto* grupa = new QGroupBox("1. Klient");
    auto* uklad = new QVBoxLayout(grupa);

    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko albo telefon");
    m_szukaj->setClearButtonEnabled(true);
    uklad->addWidget(m_szukaj);

    m_wynikiKlientow = new QListWidget;
    uklad->addWidget(m_wynikiKlientow, 1);

    auto* nowy = new QPushButton("Nowy klient…");
    uklad->addWidget(nowy);

    m_wybranyKlient = new QLabel;
    m_wybranyKlient->setWordWrap(true);
    uklad->addWidget(m_wybranyKlient);

    m_ostrzezenie = new QLabel;
    m_ostrzezenie->setWordWrap(true);
    m_ostrzezenie->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    uklad->addWidget(m_ostrzezenie);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranWypozyczenie::szukajKlientow);
    connect(m_wynikiKlientow, &QListWidget::currentRowChanged, this, [this] {
        QListWidgetItem* pozycja = m_wynikiKlientow->currentItem();
        m_idKlienta = pozycja ? pozycja->data(Qt::UserRole).toString() : QString();
        wybierzKlienta();
    });
    connect(nowy, &QPushButton::clicked, this, &EkranWypozyczenie::dodajKlienta);
    return grupa;
}

QWidget* EkranWypozyczenie::zbudujSprzet()
{
    auto* grupa = new QGroupBox("2. Sprzęt – zeskanuj naklejki czytnikiem");
    auto* uklad = new QVBoxLayout(grupa);

    m_tabelaSprzetu = new QTableWidget(0, 5);
    m_tabelaSprzetu->setHorizontalHeaderLabels({"UID", "Nazwa", "Typ", "Cechy", "Cena"});
    m_tabelaSprzetu->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelaSprzetu->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelaSprzetu->verticalHeader()->hide();
    m_tabelaSprzetu->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelaSprzetu->setSelectionBehavior(QAbstractItemView::SelectRows);
    uklad->addWidget(m_tabelaSprzetu, 1);

    m_usun = new QPushButton("Usuń zaznaczone z listy");
    auto* przyciski = new QHBoxLayout;
    przyciski->addStretch();
    przyciski->addWidget(m_usun);
    uklad->addLayout(przyciski);

    connect(m_usun, &QPushButton::clicked, this, &EkranWypozyczenie::usunZaznaczone);
    connect(m_tabelaSprzetu, &QTableWidget::itemSelectionChanged, this, [this] {
        m_usun->setEnabled(!m_tabelaSprzetu->selectedItems().isEmpty());
    });
    m_usun->setEnabled(false);
    return grupa;
}

QWidget* EkranWypozyczenie::zbudujPodsumowanie()
{
    auto* grupa = new QGroupBox("3. Okres i płatność");
    auto* uklad = new QHBoxLayout(grupa);

    uklad->addWidget(new QLabel("Liczba dni:"));
    m_dni = new QSpinBox;
    m_dni->setRange(1, 60);
    uklad->addWidget(m_dni);
    m_termin = new QLabel;
    m_termin->setStyleSheet(QString("color: %1;").arg(KOLOR_SZARY));
    uklad->addWidget(m_termin);
    uklad->addSpacing(24);

    m_cena = new QLabel;
    m_kaucja = new QLabel;
    m_razem = new QLabel;
    for (QLabel* etykieta : {m_cena, m_kaucja}) {
        uklad->addWidget(etykieta);
        uklad->addSpacing(12);
    }
    uklad->addWidget(m_razem);
    uklad->addStretch();

    auto* wyczysc = new QPushButton("Wyczyść");
    m_wypozycz = new QPushButton("Wypożycz");
    m_wypozycz->setDefault(true);
    uklad->addWidget(wyczysc);
    uklad->addWidget(m_wypozycz);

    connect(m_dni, &QSpinBox::valueChanged, this, &EkranWypozyczenie::odswiezWycene);
    connect(wyczysc, &QPushButton::clicked, this, &EkranWypozyczenie::wyczysc);
    connect(m_wypozycz, &QPushButton::clicked, this, &EkranWypozyczenie::zatwierdz);
    return grupa;
}

// ------------------------------------------------------------------ klient

void EkranWypozyczenie::szukajKlientow()
{
    m_wynikiKlientow->blockSignals(true);
    m_wynikiKlientow->clear();
    for (const Klient* klient : m_wypozyczalnia.szukajKlientow(m_szukaj->text())) {
        QString opis = klient->pelneNazwisko();
        if (!klient->telefon().isEmpty()) opis += "  ·  " + klient->telefon();
        if (m_wypozyczalnia.maPrzeterminowane(klient->id())) opis += "  ⚠";
        auto* pozycja = new QListWidgetItem(opis, m_wynikiKlientow);
        pozycja->setData(Qt::UserRole, klient->id());
        if (klient->id() == m_idKlienta) m_wynikiKlientow->setCurrentItem(pozycja);
    }
    m_wynikiKlientow->blockSignals(false);
}

void EkranWypozyczenie::wybierzKlienta()
{
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(m_idKlienta);
    if (!klient) {
        m_idKlienta.clear();
        m_wybranyKlient->setText(QString("<span style='color:%1'>Nie wybrano klienta</span>").arg(KOLOR_SZARY));
        m_ostrzezenie->clear();
    } else {
        m_wybranyKlient->setText("Klient: <b>" + klient->pelneNazwisko().toHtmlEscaped() + "</b> (" + klient->id() + ")");
        // Ustalenie MVP: tylko ostrzeżenie, wypożyczyć można
        m_ostrzezenie->setText(m_wypozyczalnia.maPrzeterminowane(klient->id())
                                   ? "Uwaga: klient ma przeterminowane wypożyczenie"
                                   : QString());
    }
    odswiezWycene();
}

void EkranWypozyczenie::dodajKlienta()
{
    QDialog okno(this);
    okno.setWindowTitle("Nowy klient");
    auto* imie = new QLineEdit;
    auto* nazwisko = new QLineEdit;
    auto* telefon = new QLineEdit;
    telefon->setPlaceholderText("np. 600100200");
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* uklad = new QFormLayout(&okno);
    uklad->addRow("Imię:", imie);
    uklad->addRow("Nazwisko:", nazwisko);
    uklad->addRow("Telefon:", telefon);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);

    // Okno zostaje otwarte, dopóki dane są błędne
    QString idNowego;
    connect(przyciski, &QDialogButtonBox::accepted, &okno, [&] {
        QString blad;
        if (m_wypozyczalnia.dodajKlienta(imie->text(), nazwisko->text(), telefon->text(), &idNowego, &blad)) {
            okno.accept();
        } else {
            QMessageBox::warning(&okno, "Nowy klient", blad);
        }
    });
    if (okno.exec() != QDialog::Accepted) {
        return;
    }

    m_idKlienta = idNowego;
    m_szukaj->blockSignals(true);
    m_szukaj->clear();
    m_szukaj->blockSignals(false);
    szukajKlientow();
    wybierzKlienta();
    emit komunikat("Dodano klienta " + idNowego, false);
}

// ------------------------------------------------------------------ sprzęt

void EkranWypozyczenie::obsluzTag(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    if (m_uidy.contains(u)) {
        emit komunikat(u + " jest już na liście", true);
        return;
    }
    QString blad;
    const Sprzet* sztuka = m_wypozyczalnia.sprzetDoWypozyczenia(u, &blad);
    if (!sztuka) {
        emit komunikat(blad, true);
        return;
    }
    m_uidy.append(u);
    odswiezSprzet();
    emit komunikat("Dodano do wypożyczenia: " + sztuka->nazwa(), false);
}

void EkranWypozyczenie::usunZaznaczone()
{
    QStringList doUsuniecia;
    for (QTableWidgetItem* komorka : m_tabelaSprzetu->selectedItems()) {
        doUsuniecia.append(m_tabelaSprzetu->item(komorka->row(), 0)->text());
    }
    for (const QString& uid : doUsuniecia) {
        m_uidy.removeAll(uid);
    }
    odswiezSprzet();
}

void EkranWypozyczenie::odswiezSprzet()
{
    // Sztuka mogła zmienić stan na innym ekranie – takie wypadają z listy
    QStringList aktualne;
    for (const QString& uid : m_uidy) {
        if (m_wypozyczalnia.sprzetDoWypozyczenia(uid)) aktualne.append(uid);
    }
    m_uidy = aktualne;

    m_tabelaSprzetu->setRowCount(0);
    for (const QString& uid : m_uidy) {
        const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid);
        const int wiersz = m_tabelaSprzetu->rowCount();
        m_tabelaSprzetu->insertRow(wiersz);
        const QStringList komorki = {sztuka->uid(), sztuka->nazwa(), sztuka->typ(), sztuka->opisCech(),
                                     zl(m_wypozyczalnia.strategia().cena(*sztuka, m_dni->value()))};
        for (int kolumna = 0; kolumna < komorki.size(); ++kolumna) {
            auto* komorka = new QTableWidgetItem(komorki[kolumna]);
            if (kolumna == 4) komorka->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_tabelaSprzetu->setItem(wiersz, kolumna, komorka);
        }
    }
    odswiezWycene();
}

// ------------------------------------------------------------------ wycena i zatwierdzenie

void EkranWypozyczenie::odswiezWycene()
{
    const int dni = m_dni->value();
    const Wypozyczalnia::Wycena wycena = m_wypozyczalnia.wycen(m_uidy, dni);

    // Ceny w tabeli zależą od liczby dni
    for (int wiersz = 0; wiersz < m_tabelaSprzetu->rowCount(); ++wiersz) {
        if (const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(m_tabelaSprzetu->item(wiersz, 0)->text())) {
            m_tabelaSprzetu->item(wiersz, 4)->setText(zl(m_wypozyczalnia.strategia().cena(*sztuka, dni)));
        }
    }

    m_termin->setText("zwrot do " + m_wypozyczalnia.zegar().dzis().addDays(dni).toString("dd.MM.yyyy"));
    m_cena->setText("Cena: " + zl(wycena.cena));
    m_kaucja->setText("Kaucja: " + zl(wycena.kaucja));
    m_razem->setText("<b style='font-size:16px'>Do zapłaty: " + zl(wycena.razem) + "</b>");
    m_wypozycz->setEnabled(!m_idKlienta.isEmpty() && !m_uidy.isEmpty());
}

void EkranWypozyczenie::zatwierdz()
{
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(m_idKlienta);
    if (!klient || m_uidy.isEmpty()) {
        return;
    }
    const int dni = m_dni->value();
    const Wypozyczalnia::Wycena wycena = m_wypozyczalnia.wycen(m_uidy, dni);

    QString idNowego;
    QString blad;
    if (!m_wypozyczalnia.wypozycz(m_idKlienta, m_uidy, dni, &idNowego, &blad)) {
        QMessageBox::warning(this, "Wypożyczenie", "Nie udało się wypożyczyć:\n" + blad);
        emit komunikat(blad, true);
        return;
    }

    const Wypozyczenie* nowe = m_wypozyczalnia.znajdzWypozyczenie(idNowego);
    QMessageBox::information(
        this, "Wypożyczenie " + idNowego,
        QString("Wypożyczenie %1 zapisane.\n\nKlient: %2\nSprzęt: %3 szt.\nZwrot do: %4\n\n"
                "Cena: %5\nKaucja: %6\nDo zapłaty: %7")
            .arg(idNowego, klient->pelneNazwisko())
            .arg(m_uidy.size())
            .arg(nowe ? nowe->dataDo().toString("dd.MM.yyyy") : QString(), zl(wycena.cena), zl(wycena.kaucja),
                 zl(wycena.razem)));
    emit komunikat("Zapisano wypożyczenie " + idNowego, false);
    wyczysc();
}

void EkranWypozyczenie::wyczysc()
{
    m_uidy.clear();
    m_idKlienta.clear();
    m_dni->setValue(1);
    m_szukaj->clear();   // odświeża też listę klientów
    szukajKlientow();
    wybierzKlienta();
    odswiezSprzet();
}

void EkranWypozyczenie::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    szukajKlientow();
    wybierzKlienta();
    odswiezSprzet();
}
