#include "gui/okno_rezerwacji.h"

#include <algorithm>

#include <QComboBox>
#include <QCompleter>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>

#include "gui/kwota.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_UWAGA = "#bc4c00";

QString nazwaRodzaju(const QString& rodzaj)
{
    return Rezerwacja::Pozycja{rodzaj, QString()}.opis().remove(" cm").trimmed();
}

}  // namespace

OknoRezerwacji::OknoRezerwacji(const Wypozyczalnia& wypozyczalnia, const Rezerwacja* zmieniana, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_dostepne(wypozyczalnia.rodzajeIRozmiary())
{
    setWindowTitle(zmieniana ? "Zmiana rezerwacji " + zmieniana->id() : QString("Rezerwacja przez telefon"));
    resize(560, 560);
    const QDate dzis = wypozyczalnia.zegar().dzis();

    m_nazwisko = new QLineEdit;
    m_imie = new QLineEdit;
    m_telefon = new QLineEdit;
    m_od = new QDateEdit(dzis);
    m_od->setMinimumDate(dzis);
    m_od->setCalendarPopup(true);
    m_od->setDisplayFormat("ddd dd.MM.yyyy");
    m_dni = new QSpinBox;
    m_dni->setRange(1, 30);
    m_godzina = new QComboBox;
    m_godzina->addItem("nie wiadomo");
    for (QTime g(7, 0); g <= QTime(21, 0); g = g.addSecs(30 * 60)) m_godzina->addItem(g.toString("HH:mm"), g);

    m_rodzaj = new QComboBox;
    for (const Rezerwacja::Pozycja& p : std::as_const(m_dostepne)) {
        if (m_rodzaj->findData(p.rodzaj) < 0) m_rodzaj->addItem(nazwaRodzaju(p.rodzaj), p.rodzaj);
    }
    m_rozmiar = new QComboBox;
    auto* dodaj = new QPushButton("Dodaj");
    auto* usun = new QPushButton("Usuń zaznaczone");
    m_tabela = nowaTabela({"Sprzęt", "Wolne w tym terminie"}, 0);
    m_cena = new QLabel;
    m_uwaga = new QLabel;
    m_uwaga->setWordWrap(true);
    m_uwaga->setStyleSheet(QString("color: %1;").arg(KOLOR_UWAGA));
    auto* przyciski = new QDialogButtonBox;
    m_zapisz = przyciski->addButton(zmieniana ? "Zapisz zmiany" : "Zarezerwuj", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    if (zmieniana) {
        m_idZmienianej = zmieniana->id();
        m_pozycje = zmieniana->pozycje();
        m_od->setDate(zmieniana->dataOd());
        m_dni->setMaximum(std::max(30, zmieniana->liczbaDni()));
        m_dni->setValue(zmieniana->liczbaDni());
        if (zmieniana->godzina().isValid()) {
            if (m_godzina->findData(zmieniana->godzina()) < 0) m_godzina->addItem(zmieniana->godzina().toString("HH:mm"), zmieniana->godzina());
            m_godzina->setCurrentIndex(m_godzina->findData(zmieniana->godzina()));
        }
        auto* kto = new QLabel(zmieniana->klient().pelneNazwisko() + ", tel. " + zmieniana->klient().telefon());
        kto->setTextFormat(Qt::PlainText);
        uklad->addRow("Klient:", kto);
        for (QLineEdit* pole : {m_nazwisko, m_imie, m_telefon}) {
            pole->setParent(this);
            pole->hide();
        }
    } else {
        // Stały klient: po wybraniu z podpowiedzi wypełniają się wszystkie trzy pola
        QStringList znani;
        for (const Klient& k : wypozyczalnia.klienci()) {
            if (!k.usuniety()) znani << k.nazwisko() + " " + k.imie() + ", " + k.telefon();
        }
        auto* podpowiedzi = new QCompleter(znani, this);
        podpowiedzi->setCaseSensitivity(Qt::CaseInsensitive);
        podpowiedzi->setFilterMode(Qt::MatchContains);
        m_nazwisko->setCompleter(podpowiedzi);
        m_nazwisko->setPlaceholderText("nazwisko albo telefon stałego klienta");
        connect(podpowiedzi, QOverload<const QString&>::of(&QCompleter::activated), this, [this](const QString& wybrany) {
            for (const Klient& k : m_wypozyczalnia.klienci()) {
                if (k.nazwisko() + " " + k.imie() + ", " + k.telefon() != wybrany) continue;
                m_nazwisko->setText(k.nazwisko());
                m_imie->setText(k.imie());
                m_telefon->setText(k.telefon());
                return;
            }
        }, Qt::QueuedConnection);   // po tym, jak QCompleter sam wpisze wybraną linię
        uklad->addRow("Nazwisko:", m_nazwisko);
        uklad->addRow("Imię:", m_imie);
        uklad->addRow("Telefon:", m_telefon);
    }
    uklad->addRow("Odbiór:", m_od);
    uklad->addRow("Godzina odbioru:", m_godzina);
    uklad->addRow("Na ile dni:", m_dni);
    auto* wybor = new QHBoxLayout;
    wybor->addWidget(m_rodzaj, 1);
    wybor->addWidget(m_rozmiar);
    wybor->addWidget(dodaj);
    wybor->addWidget(usun);
    uklad->addRow("Sprzęt:", wybor);
    uklad->addRow(m_tabela);
    uklad->addRow(m_uwaga);
    uklad->addRow(m_cena);
    uklad->addRow(przyciski);

    connect(m_rodzaj, &QComboBox::currentIndexChanged, this, &OknoRezerwacji::pokazRozmiary);
    connect(dodaj, &QPushButton::clicked, this, [this] {
        if (m_rozmiar->currentIndex() < 0) return;
        m_pozycje.append({m_rodzaj->currentData().toString(), m_rozmiar->currentData().toString()});
        przelicz();
    });
    connect(usun, &QPushButton::clicked, this, [this] {
        if (m_tabela->currentRow() < 0) return;
        m_pozycje.removeAt(m_tabela->currentRow());
        przelicz();
    });
    connect(m_od, &QDateEdit::dateChanged, this, &OknoRezerwacji::pokazRozmiary);
    connect(m_dni, &QSpinBox::valueChanged, this, &OknoRezerwacji::pokazRozmiary);
    for (QLineEdit* pole : {m_nazwisko, m_telefon}) connect(pole, &QLineEdit::textChanged, this, &OknoRezerwacji::przelicz);
    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    dodaj->setAutoDefault(false);
    usun->setAutoDefault(false);
    pokazRozmiary();
}

Rezerwacja::Dane OknoRezerwacji::dane() const
{
    return {Klient(QString(), m_imie->text().simplified(), m_nazwisko->text().simplified(), m_telefon->text().simplified()),
            m_od->date(), m_od->date().addDays(m_dni->value()), m_godzina->currentData().toTime(), m_pozycje};
}

int OknoRezerwacji::wolne(const Rezerwacja::Pozycja& pozycja) const
{
    const QList<int> dni = m_wypozyczalnia.wolneWDniach(pozycja, m_od->date(), m_dni->value() + 1, m_idZmienianej);
    return *std::min_element(dni.begin(), dni.end());
}

void OknoRezerwacji::pokazRozmiary()
{
    const QString wybrany = m_rozmiar->currentData().toString();
    m_rozmiar->clear();
    for (const Rezerwacja::Pozycja& p : std::as_const(m_dostepne)) {
        if (p.rodzaj == m_rodzaj->currentData().toString()) {
            m_rozmiar->addItem(QString("%1 (wolne: %2)").arg(p.rozmiar).arg(std::max(0, wolne(p))), p.rozmiar);
        }
    }
    m_rozmiar->setCurrentIndex(std::max(0, m_rozmiar->findData(wybrany)));
    przelicz();
}

void OknoRezerwacji::przelicz()
{
    QStringList braki;
    m_tabela->setRowCount(0);
    for (const Rezerwacja::Pozycja& p : std::as_const(m_pozycje)) {
        const int ile = wolne(p);
        dodajWiersz(m_tabela, {p.opis(), QString::number(std::max(0, ile))});
        if (ile < m_pozycje.count(p) && !braki.contains(p.opis())) braki << p.opis();
    }
    m_uwaga->setText("W tym terminie zabraknie: " + braki.join(", "));
    m_uwaga->setVisible(!braki.isEmpty());
    const int dni = m_dni->value();
    const Wypozyczalnia::Wycena w = Wypozyczalnia::wycenRezerwacje(m_pozycje, m_wypozyczalnia.cennik(), m_od->date(), dni);
    m_cena->setText(QString("Zwrot do: <b>%1</b> &nbsp;·&nbsp; cena: <b>%2</b> &nbsp;·&nbsp; kaucja: <b>%3</b>")
                        .arg(m_od->date().addDays(dni).toString("dd.MM.yyyy"), zl(w.cena), zl(w.kaucja)));
    const bool klient = !m_idZmienianej.isEmpty() || (!m_nazwisko->text().trimmed().isEmpty() && !m_telefon->text().trimmed().isEmpty());
    m_zapisz->setEnabled(klient && !m_pozycje.isEmpty() && braki.isEmpty());
}
