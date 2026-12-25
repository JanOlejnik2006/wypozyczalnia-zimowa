#include "gui/ekran_wypozyczenie.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include "dane/siec_oddzialow.h"
#include "dokumenty/dokument.h"
#include "gui/kwota.h"
#include "gui/okno_klienta.h"
#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_OK = "#1a7f37";
const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#6e7781";
constexpr int MAKS_DNI = 60;
constexpr int MAKS_KLIENTOW = 100;   // na liście wyników; resztę znajduje wyszukiwanie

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

    m_ostatnie = new QFrame;
    m_ostatnie->setObjectName("ostatnie");
    m_ostatnie->setStyleSheet("QFrame#ostatnie { border: 1px solid #1a7f37; border-radius: 4px; background: rgba(26, 127, 55, 30); }");
    m_opisOstatniego = new QLabel;
    m_opisOstatniego->setWordWrap(true);
    auto* umowa = new QPushButton("Umowa (PDF)");
    auto* ukladOstatniego = new QHBoxLayout(m_ostatnie);
    ukladOstatniego->addWidget(m_opisOstatniego, 1);
    ukladOstatniego->addWidget(umowa);
    uklad->addWidget(m_ostatnie);
    m_ostatnie->hide();
    connect(umowa, &QPushButton::clicked, this, [this] {
        QString blad;
        if (!Dokument::pokaz(m_wypozyczalnia, m_idOstatniego, &blad)) QMessageBox::warning(this, "Umowa", blad);
    });

    // Zmiana daty (symulacja czasu) zmienia termin zwrotu i ostrzeżenia o przeterminowanych
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, [this] {
        wybierzKlienta();
        odswiezWycene();
    });

    odswiezTaryfy();
    szukajKlientow();
    odswiezWycene();
}

// ------------------------------------------------------------------ budowa ekranu

QWidget* EkranWypozyczenie::zbudujKlienta()
{
    auto* grupa = new QGroupBox("1. Klient");
    auto* uklad = new QVBoxLayout(grupa);

    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko albo telefon, Enter wybiera");
    m_szukaj->setClearButtonEnabled(true);
    uklad->addWidget(m_szukaj);

    m_wynikiKlientow = new QListWidget;
    uklad->addWidget(m_wynikiKlientow, 1);

    auto* nowy = new QPushButton("Nowy klient…");
    m_konto = new QPushButton("Konto ze strony…");
    m_konto->setToolTip("Klient, który założył konto na stronie WWW – bez przepisywania danych");
    m_konto->setEnabled(false);
    auto* przyciski = new QHBoxLayout;
    przyciski->addWidget(nowy);
    przyciski->addWidget(m_konto);
    uklad->addLayout(przyciski);

    m_wybranyKlient = new QLabel;
    m_wybranyKlient->setWordWrap(true);
    uklad->addWidget(m_wybranyKlient);

    m_ostrzezenie = new QLabel;
    m_ostrzezenie->setWordWrap(true);
    m_ostrzezenie->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    uklad->addWidget(m_ostrzezenie);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranWypozyczenie::szukajKlientow);
    connect(m_szukaj, &QLineEdit::returnPressed, this, &EkranWypozyczenie::wybierzEnterem);
    connect(m_wynikiKlientow, &QListWidget::currentRowChanged, this, [this] {
        QListWidgetItem* pozycja = m_wynikiKlientow->currentItem();
        m_idKlienta = pozycja ? pozycja->data(Qt::UserRole).toString() : QString();
        wybierzKlienta();
    });
    connect(nowy, &QPushButton::clicked, this, &EkranWypozyczenie::dodajKlienta);
    connect(m_konto, &QPushButton::clicked, this, &EkranWypozyczenie::znajdzKonto);
    return grupa;
}

QWidget* EkranWypozyczenie::zbudujSprzet()
{
    auto* grupa = new QGroupBox("2. Sprzęt – zeskanuj naklejki czytnikiem");
    auto* uklad = new QVBoxLayout(grupa);

    m_opisRezerwacji = new QLabel;
    m_opisRezerwacji->setWordWrap(true);
    m_opisRezerwacji->hide();
    uklad->addWidget(m_opisRezerwacji);

    m_tabelaSprzetu = new QTableWidget(0, 5);
    m_tabelaSprzetu->setHorizontalHeaderLabels({"UID", "Nazwa", "Typ", "Cechy", "Cena"});
    m_tabelaSprzetu->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabelaSprzetu->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tabelaSprzetu->verticalHeader()->hide();
    m_tabelaSprzetu->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabelaSprzetu->setSelectionBehavior(QAbstractItemView::SelectRows);
    uklad->addWidget(m_tabelaSprzetu, 1);

    m_odlozone = new QLabel;
    m_odlozone->setWordWrap(true);
    m_odlozone->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    m_odlozone->hide();
    uklad->addWidget(m_odlozone);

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
    auto* calosc = new QVBoxLayout(grupa);
    auto* uklad = new QHBoxLayout;
    calosc->addLayout(uklad);

    uklad->addWidget(new QLabel("Taryfa:"));
    m_taryfa = new QComboBox;
    uklad->addWidget(m_taryfa);
    uklad->addSpacing(12);
    m_opisOkresu = new QLabel("Liczba dni:");
    uklad->addWidget(m_opisOkresu);
    m_okres = new QSpinBox;
    m_okres->setRange(1, MAKS_DNI);
    uklad->addWidget(m_okres);
    uklad->addWidget(new QLabel("zwrot:"));
    m_zwrot = new QDateEdit;
    m_zwrot->setCalendarPopup(true);
    m_zwrot->setDisplayFormat("ddd dd.MM.yyyy");
    m_zwrot->setLocale(QLocale(QLocale::Polish, QLocale::Poland));
    uklad->addWidget(m_zwrot);
    m_termin = new QLabel;
    m_termin->setStyleSheet(QString("color: %1;").arg(KOLOR_SZARY));
    uklad->addWidget(m_termin);
    m_komplet = new QLabel;
    m_komplet->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_OK));
    uklad->addSpacing(12);
    uklad->addWidget(m_komplet);
    uklad->addStretch();

    m_sprowadzone = new QCheckBox;
    m_sprowadzone->setStyleSheet(QString("color: %1; font-weight: bold;").arg(KOLOR_UWAGA));
    calosc->addWidget(m_sprowadzone);

    uklad = new QHBoxLayout;
    calosc->addLayout(uklad);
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

    connect(m_taryfa, &QComboBox::currentIndexChanged, this, &EkranWypozyczenie::zmienTaryfe);
    connect(m_okres, &QSpinBox::valueChanged, this, &EkranWypozyczenie::odswiezWycene);
    connect(m_zwrot, &QDateEdit::dateChanged, this, [this](const QDate& dzien) {
        m_okres->setValue(int(m_wypozyczalnia.zegar().dzis().daysTo(dzien)));
    });
    connect(m_sprowadzone, &QCheckBox::toggled, this, &EkranWypozyczenie::odswiezWycene);
    connect(wyczysc, &QPushButton::clicked, this, &EkranWypozyczenie::wyczysc);
    connect(m_wypozycz, &QPushButton::clicked, this, &EkranWypozyczenie::zatwierdz);
    return grupa;
}

// ------------------------------------------------------------------ klient

void EkranWypozyczenie::szukajKlientow()
{
    const QSet<QString> spoznieni = m_wypozyczalnia.spoznieni();
    // Ekran stoi przodem do ludzi przy ladzie, więc bez szukania nie widać nazwisk ani telefonów
    const bool szukanie = !m_szukaj->text().trimmed().isEmpty();
    const std::vector<const Klient*> znalezieni = szukanie ? m_wypozyczalnia.szukajKlientow(m_szukaj->text())
                                                           : std::vector<const Klient*>();

    m_wynikiKlientow->blockSignals(true);
    m_wynikiKlientow->clear();
    if (znalezieni.empty()) {
        auto* pusto = new QListWidgetItem(szukanie ? "Nie ma takiego klienta" : "Wpisz początek nazwiska albo telefon", m_wynikiKlientow);
        pusto->setFlags(Qt::NoItemFlags);
    }
    for (const Klient* klient : znalezieni) {
        if (m_wynikiKlientow->count() == MAKS_KLIENTOW) {
            auto* reszta = new QListWidgetItem(QString("… i %1 innych, wpisz więcej liter").arg(znalezieni.size() - MAKS_KLIENTOW),
                                               m_wynikiKlientow);
            reszta->setFlags(Qt::NoItemFlags);   // nie do wybrania
            break;
        }
        QString opis = klient->pelneNazwisko();
        if (!klient->telefon().isEmpty()) opis += "  ·  " + klient->telefon();
        if (spoznieni.contains(klient->id())) opis += "  ⚠";
        auto* pozycja = new QListWidgetItem(opis, m_wynikiKlientow);
        pozycja->setData(Qt::UserRole, klient->id());
        if (klient->id() == m_idKlienta) m_wynikiKlientow->setCurrentItem(pozycja);
    }
    m_wynikiKlientow->blockSignals(false);
}

void EkranWypozyczenie::wybierzEnterem()
{
    QListWidgetItem* pierwszy = m_wynikiKlientow->item(0);
    if (!pierwszy || !(pierwszy->flags() & Qt::ItemIsSelectable)) return;
    if (!m_wynikiKlientow->currentItem()) m_wynikiKlientow->setCurrentRow(0);
    if (m_wynikiKlientow->count() > 1) m_wynikiKlientow->setFocus();   // dalej strzałkami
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
    OknoKlienta okno(m_wypozyczalnia, QString(), this);
    if (okno.exec() != QDialog::Accepted) {
        return;
    }
    pokazKlienta(okno.idKlienta());
    emit komunikat((okno.istnial() ? "Klient był już na liście: " : "Dodano klienta ") + okno.idKlienta(), false);
}

bool EkranWypozyczenie::pusty() const
{
    return m_idKlienta.isEmpty() && m_uidy.isEmpty() && !m_rezerwacja;
}

void EkranWypozyczenie::pokazKlienta(const QString& id)
{
    m_idKlienta = id;
    m_szukaj->blockSignals(true);
    m_szukaj->setText(m_wypozyczalnia.znajdzKlienta(id)->pelneNazwisko());   // żeby był widoczny na liście
    m_szukaj->blockSignals(false);
    szukajKlientow();
    wybierzKlienta();
}

// ------------------------------------------------------------------ konta i rezerwacje ze strony WWW

void EkranWypozyczenie::ustawSiec(SiecOddzialow* siec)
{
    m_siec = siec;
    m_konto->setEnabled(siec);
}

void EkranWypozyczenie::znajdzKonto()
{
    const QString tytul = "Konto ze strony";
    bool ok = false;
    const QString nazwisko = QInputDialog::getText(this, tytul, "Nazwisko klienta (co najmniej 2 litery):", QLineEdit::Normal,
                                                   m_szukaj->text(), &ok).trimmed();
    if (!ok || nazwisko.size() < 2 || !m_siec) {
        return;
    }
    m_siec->szukajKont(nazwisko, this, [this, tytul, nazwisko](const std::vector<Klient>& konta, const QString& bladSieci) {
        if (!bladSieci.isEmpty() || konta.empty()) {
            QMessageBox::information(this, tytul, bladSieci.isEmpty() ? "Nikt o nazwisku „" + nazwisko + "” nie ma konta na stronie."
                                                                      : "Nie udało się sprawdzić: " + bladSieci);
            return;
        }
        QStringList opisy;
        for (const Klient& konto : konta) opisy << konto.pelneNazwisko() + "  ·  " + konto.telefon();
        bool wybrano = false;
        const QString wybrany = QInputDialog::getItem(this, tytul, "Klient:", opisy, 0, false, &wybrano);
        if (!wybrano) {
            return;
        }
        QString id;
        QString blad;
        if (!m_wypozyczalnia.klientZKonta(konta[std::size_t(opisy.indexOf(wybrany))], &id, &blad)) {
            QMessageBox::warning(this, tytul, "Nie udało się zapisać klienta:\n" + blad);
            return;
        }
        pokazKlienta(id);
        emit komunikat("Klient z kontem na stronie: " + m_wypozyczalnia.znajdzKlienta(id)->pelneNazwisko(), false);
    });
}

void EkranWypozyczenie::zacznijRezerwacje(const Rezerwacja& rezerwacja)
{
    QString id;
    QString blad;
    if (!m_wypozyczalnia.klientZKonta(rezerwacja.klient(), &id, &blad)) {
        QMessageBox::warning(this, "Rezerwacja " + rezerwacja.id(), "Nie udało się zapisać klienta:\n" + blad);
        return;
    }
    wyczysc();
    m_rezerwacja = rezerwacja;
    m_taryfa->setCurrentIndex(std::max(0, m_taryfa->findData(rezerwacja.taryfa())));
    m_okres->setValue(int(m_wypozyczalnia.zegar().dzis().daysTo(rezerwacja.dataDo())));
    pokazKlienta(id);
    emit komunikat("Zeskanuj sprzęt z rezerwacji " + rezerwacja.id(), false);
}

void EkranWypozyczenie::odswiezRezerwacje(const QDate& zwrot)
{
    m_opisRezerwacji->setVisible(m_rezerwacja.has_value());
    if (m_rezerwacja) {
        std::vector<const Sprzet*> sztuki;
        for (const QString& uid : std::as_const(m_uidy)) {
            if (const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid)) sztuki.push_back(sztuka);
        }
        QList<Rezerwacja::Pozycja> braki = m_rezerwacja->brakujace(sztuki);
        QStringList rzeczy;
        for (const Rezerwacja::Pozycja& p : m_rezerwacja->pozycje()) rzeczy << (braki.removeOne(p) ? "☐ " : "☑ ") + p.opis();
        m_opisRezerwacji->setText("Rezerwacja " + m_rezerwacja->id() + ":  " + rzeczy.join("   "));
    }

    QStringList odlozone;
    const QStringList zagrozone = m_uidy.isEmpty() ? QStringList()
        : m_wypozyczalnia.zagrozoneRezerwacje(m_uidy, zwrot, m_rezerwacja ? m_rezerwacja->id() : QString());
    for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
        if (zagrozone.contains(r.id())) odlozone << r.id() + " (odbiór " + r.dataOd().toString("d.MM") + ")";
    }
    m_odlozone->setText("Uwaga: ten sprzęt jest odłożony dla rezerwacji " + odlozone.join(", "));
    m_odlozone->setVisible(!odlozone.isEmpty());   // tylko ostrzeżenie, wypożyczyć można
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
                                     QString()};   // cenę wpisuje odswiezWycene()
        for (int kolumna = 0; kolumna < komorki.size(); ++kolumna) {
            auto* komorka = new QTableWidgetItem(komorki[kolumna]);
            if (kolumna == 4) komorka->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_tabelaSprzetu->setItem(wiersz, kolumna, komorka);
        }
    }
    odswiezWycene();
}

// ------------------------------------------------------------------ taryfa, wycena i zatwierdzenie

QString EkranWypozyczenie::taryfa() const
{
    const QString wybrana = m_taryfa->currentData().toString();
    return wybrana.isEmpty() ? m_wypozyczalnia.najtanszaTaryfa(m_uidy, m_okres->value()) : wybrana;
}

bool EkranWypozyczenie::naGodziny() const
{
    return m_wypozyczalnia.strategia(m_taryfa->currentData().toString()).godzinowa();
}

bool EkranWypozyczenie::sprowadzone() const
{
    return !m_sprowadzone->isHidden() && m_sprowadzone->isChecked();
}

void EkranWypozyczenie::odswiezTaryfy()
{
    const QString poprzednia = m_taryfa->currentData().toString();
    m_taryfa->blockSignals(true);
    m_taryfa->clear();
    m_taryfa->addItem("Najtańsza na dni", QString());   // tę samą wybiera strona WWW
    // Polimorfizm: nazwy przez StrategiaCeny* – ekran nie zna konkretnych taryf
    for (const StrategiaCeny* strategia : m_wypozyczalnia.dostepneStrategie()) {
        m_taryfa->addItem(strategia->nazwa(), strategia->klucz());
    }
    m_taryfa->setCurrentIndex(std::max(0, m_taryfa->findData(poprzednia)));
    m_taryfa->blockSignals(false);
    zmienTaryfe();
}

void EkranWypozyczenie::zmienTaryfe()
{
    const bool godziny = naGodziny();
    m_opisOkresu->setText(godziny ? "Liczba godzin:" : "Liczba dni:");
    m_okres->setMaximum(godziny ? Wypozyczalnia::MAKS_GODZIN : MAKS_DNI);
    odswiezWycene();
}

void EkranWypozyczenie::odswiezWycene()
{
    const int okres = m_okres->value();
    const Rezerwacja* rezerwacja = m_rezerwacja ? &*m_rezerwacja : nullptr;
    const double doplata = m_wypozyczalnia.cennik().oplaty().zamowienie;
    m_sprowadzone->setText("Na liście jest sprzęt z innego oddziału. Sprowadzony na zamówienie klienta: +" + zl(doplata) + " za sztukę");
    m_sprowadzone->setVisible(doplata > 0 && std::any_of(m_uidy.begin(), m_uidy.end(), [this](const QString& uid) {
        return m_wypozyczalnia.zInnegoOddzialu(uid);
    }));
    const QString klucz = taryfa();
    const Wypozyczalnia::Wycena wycena = m_wypozyczalnia.wycen(m_uidy, okres, klucz, rezerwacja, sprowadzone());

    // Ceny w tabeli zależą od taryfy, okresu i kompletów
    for (int wiersz = 0; wiersz < m_tabelaSprzetu->rowCount(); ++wiersz) {
        m_tabelaSprzetu->item(wiersz, 4)->setText(zl(wycena.ceny.value(m_tabelaSprzetu->item(wiersz, 0)->text())));
    }

    const QDateTime teraz = m_wypozyczalnia.zegar().teraz();
    const bool godziny = naGodziny();
    const QDateTime zwrot = godziny ? teraz.addSecs(okres * 3600) : teraz.addDays(okres);
    m_termin->setText(zwrot.toString("dd.MM.yyyy HH:mm"));
    m_termin->setVisible(godziny);
    m_zwrot->setVisible(!godziny);
    m_zwrot->blockSignals(true);
    m_zwrot->setDateRange(teraz.date().addDays(1), teraz.date().addDays(MAKS_DNI));
    m_zwrot->setDate(zwrot.date());
    m_zwrot->blockSignals(false);
    odswiezRezerwacje(zwrot.date());
    m_komplet->setText(wycena.komplety.isEmpty()
                           ? QString()
                           : wycena.komplety.join(", ") + ": taniej o " + zl(wycena.rabat));
    const bool sama = m_taryfa->currentData().toString().isEmpty() && !m_uidy.isEmpty();
    m_cena->setText("Cena: " + zl(wycena.cena)
                    + (sama ? " (" + m_wypozyczalnia.strategia(klucz).nazwa().toLower() + ")" : QString()));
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
    const int okres = m_okres->value();
    const Rezerwacja* rezerwacja = m_rezerwacja ? &*m_rezerwacja : nullptr;
    const QString klucz = taryfa();
    const Wypozyczalnia::Wycena wycena = m_wypozyczalnia.wycen(m_uidy, okres, klucz, rezerwacja, sprowadzone());

    QString idNowego;
    QString blad;
    if (!m_wypozyczalnia.wypozycz(m_idKlienta, m_uidy, okres, &idNowego, &blad, klucz, rezerwacja, sprowadzone())) {
        QMessageBox::warning(this, "Wypożyczenie", "Nie udało się wypożyczyć:\n" + blad);
        emit komunikat(blad, true);
        return;
    }

    const Wypozyczenie* nowe = m_wypozyczalnia.znajdzWypozyczenie(idNowego);
    const QString potwierdzenie =
        QString("Zapisano <b>%1</b>: %2, %3 szt., zwrot do %4 &nbsp;·&nbsp; cena %5 + kaucja %6 = <b style='font-size:16px'>%7</b>")
            .arg(idNowego, klient->pelneNazwisko().toHtmlEscaped())
            .arg(m_uidy.size())
            .arg(nowe ? nowe->opisTerminu() : QString(), zl(wycena.cena), zl(wycena.kaucja), zl(wycena.razem));
    emit komunikat("Zapisano wypożyczenie " + idNowego, false);
    wyczysc();
    m_idOstatniego = idNowego;
    m_opisOstatniego->setText(potwierdzenie);
    m_ostatnie->show();
}

void EkranWypozyczenie::wyczysc()
{
    m_uidy.clear();
    m_idKlienta.clear();
    m_rezerwacja.reset();
    m_sprowadzone->setChecked(false);
    m_ostatnie->hide();
    m_taryfa->setCurrentIndex(0);
    m_okres->setValue(1);
    m_szukaj->clear();   // odświeża też listę klientów
    szukajKlientow();
    wybierzKlienta();
    odswiezSprzet();
}

void EkranWypozyczenie::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiezTaryfy();
    szukajKlientow();
    wybierzKlienta();
    odswiezSprzet();
}
