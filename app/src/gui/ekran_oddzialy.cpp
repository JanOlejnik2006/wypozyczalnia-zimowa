#include "gui/ekran_oddzialy.h"

#include <algorithm>

#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTime>
#include <QVBoxLayout>

#include "dane/kolejka_sync.h"
#include "dane/siec_oddzialow.h"
#include "logika/wypozyczalnia.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_SZARY = "#6e7781";
const char* KOLOR_UWAGA = "#bc4c00";

QString zl(double kwota)
{
    return QString::number(kwota, 'f', 2) + " zł";
}

QTableWidget* tabela(const QStringList& naglowki, int rozciagana)
{
    auto* wynik = new QTableWidget(0, naglowki.size());
    wynik->setHorizontalHeaderLabels(naglowki);
    wynik->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    wynik->horizontalHeader()->setSectionResizeMode(rozciagana, QHeaderView::Stretch);
    wynik->verticalHeader()->hide();
    wynik->setEditTriggers(QAbstractItemView::NoEditTriggers);
    wynik->setSelectionBehavior(QAbstractItemView::SelectRows);
    wynik->setSelectionMode(QAbstractItemView::SingleSelection);
    return wynik;
}

// Wypełnia tabelę; pierwsza komórka niesie klucz wiersza (UID albo ID), zaznaczenie zostaje
void wypelnij(QTableWidget* tabela, const std::vector<QStringList>& wiersze, const QStringList& klucze)
{
    const int poprzedni = tabela->currentRow();
    const QString klucz = poprzedni >= 0 ? tabela->item(poprzedni, 0)->data(Qt::UserRole).toString() : QString();
    tabela->blockSignals(true);
    tabela->clearSelection();
    tabela->setCurrentCell(-1, -1);
    tabela->setRowCount(static_cast<int>(wiersze.size()));
    for (int w = 0; w < tabela->rowCount(); ++w) {
        for (int k = 0; k < tabela->columnCount(); ++k) {
            tabela->setItem(w, k, new QTableWidgetItem(wiersze[w][k]));
        }
        tabela->item(w, 0)->setData(Qt::UserRole, klucze[w]);
        if (klucze[w] == klucz) tabela->selectRow(w);
    }
    tabela->blockSignals(false);
}

QString zaznaczonyKlucz(const QTableWidget* tabela)
{
    const QList<QTableWidgetItem*> zaznaczone = tabela->selectedItems();
    return zaznaczone.isEmpty() ? QString() : tabela->item(zaznaczone.first()->row(), 0)->data(Qt::UserRole).toString();
}

}  // namespace

EkranOddzialy::EkranOddzialy(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_stan = new QLabel;
    auto* odswiez = new QPushButton("Odśwież");
    auto* gora = new QHBoxLayout;
    gora->addWidget(m_stan, 1);
    gora->addWidget(odswiez);

    // --- Sprzęt w innych oddziałach ---
    auto* grupaSprzetu = new QGroupBox("Dostępny sprzęt w innych oddziałach");
    m_typ = new QComboBox;
    m_typ->addItem("Wszystkie typy");
    m_typ->addItems(m_wypozyczalnia.cennik().typy());
    m_zamow = new QPushButton;
    auto* akcjeSprzetu = new QHBoxLayout;
    akcjeSprzetu->addWidget(m_typ);
    akcjeSprzetu->addStretch();
    akcjeSprzetu->addWidget(m_zamow);
    m_tabelaSprzetu = tabela({"Oddział", "Typ", "Sprzęt", "Cechy", "UID"}, 2);
    auto* ukladSprzetu = new QVBoxLayout(grupaSprzetu);
    ukladSprzetu->addWidget(m_tabelaSprzetu, 1);
    ukladSprzetu->addLayout(akcjeSprzetu);

    // --- Zamówienia ---
    auto* grupaZamowien = new QGroupBox("Zamówienia");
    m_tabelaZamowien = tabela({"Kierunek", "Sprzęt", "UID", "Skąd", "Dokąd", "Status", "Dopłata"}, 1);
    m_wyslij = new QPushButton("Wyślij");
    m_przyjmij = new QPushButton("Przyjmij dostawę");
    m_anuluj = new QPushButton("Anuluj zamówienie");
    auto* akcjeZamowien = new QHBoxLayout;
    akcjeZamowien->addStretch();
    akcjeZamowien->addWidget(m_anuluj);
    akcjeZamowien->addWidget(m_wyslij);
    akcjeZamowien->addWidget(m_przyjmij);
    auto* ukladZamowien = new QVBoxLayout(grupaZamowien);
    ukladZamowien->addWidget(m_tabelaZamowien, 1);
    ukladZamowien->addLayout(akcjeZamowien);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(grupaSprzetu, 1);
    uklad->addWidget(grupaZamowien, 1);

    connect(odswiez, &QPushButton::clicked, this, &EkranOddzialy::pobierz);
    connect(m_typ, &QComboBox::currentIndexChanged, this, &EkranOddzialy::pokazDostepne);
    connect(m_tabelaSprzetu, &QTableWidget::itemSelectionChanged, this, &EkranOddzialy::odswiezPrzyciski);
    connect(m_tabelaZamowien, &QTableWidget::itemSelectionChanged, this, &EkranOddzialy::odswiezPrzyciski);
    connect(m_zamow, &QPushButton::clicked, this, &EkranOddzialy::zamow);
    connect(m_wyslij, &QPushButton::clicked, this, &EkranOddzialy::wyslij);
    connect(m_przyjmij, &QPushButton::clicked, this, &EkranOddzialy::przyjmij);
    connect(m_anuluj, &QPushButton::clicked, this, &EkranOddzialy::anuluj);
    ustawSiec(nullptr);
}

void EkranOddzialy::ustawSiec(SiecOddzialow* siec)
{
    m_siec = siec;
    m_stan->setText(siec ? QString()
                         : QString("<span style='color:%1'>Serwer wyłączony – ten ekran działa tylko online</span>").arg(KOLOR_BLAD));
    odswiezPrzyciski();
}

// ------------------------------------------------------------------ dane z serwera

void EkranOddzialy::pobierz()
{
    if (!m_siec || !isVisible()) return;
    const auto brak = [this](const QString& blad) {
        m_stan->setText(QString("<span style='color:%1'>Nie udało się pobrać danych: %2</span>").arg(KOLOR_BLAD, blad.toHtmlEscaped()));
    };
    m_siec->pobierzDostepne(this, [this, brak](std::vector<std::unique_ptr<Sprzet>> sprzet, const QString& blad) {
        if (!blad.isEmpty()) return brak(blad);
        m_dostepne = std::move(sprzet);
        pokazDostepne();
        m_stan->setText(QString("<span style='color:%1'>Dane z serwera z %2</span>")
                            .arg(KOLOR_SZARY, QTime::currentTime().toString("HH:mm:ss")));
    });
    m_siec->pobierzZamowienia(this, [this, brak](std::vector<Zamowienie> zamowienia, const QString& blad) {
        if (!blad.isEmpty()) return brak(blad);
        m_zamowienia = std::move(zamowienia);
        pokazZamowienia();
    });
}

void EkranOddzialy::pokazDostepne()
{
    std::vector<QStringList> wiersze;
    QStringList klucze;
    for (const std::unique_ptr<Sprzet>& s : m_dostepne) {
        if (m_typ->currentIndex() > 0 && s->typ() != m_typ->currentText()) continue;
        wiersze.push_back({s->lokalizacja(), s->typ(), s->nazwa(), s->opisCech(), s->uid()});
        klucze << s->uid();
    }
    wypelnij(m_tabelaSprzetu, wiersze, klucze);
    odswiezPrzyciski();
}

void EkranOddzialy::pokazZamowienia()
{
    std::vector<QStringList> wiersze;
    QStringList klucze;
    for (const Zamowienie& z : m_zamowienia) {
        const bool doNas = z.doOddzialu() == m_wypozyczalnia.oddzial();
        const QString nazwa = z.sprzet()["nazwa"].toString();
        wiersze.push_back({doNas ? "do nas" : "od nas", nazwa.isEmpty() ? z.uid() : nazwa, z.uid(), z.zOddzialu(),
                           z.doOddzialu(), statusDoWyswietlenia(z.status()), zl(z.doplata())});
        klucze << z.id();
    }
    wypelnij(m_tabelaZamowien, wiersze, klucze);
    // Wyróżnione te, które czekają na ruch tego oddziału
    for (int w = 0; w < m_tabelaZamowien->rowCount(); ++w) {
        const Zamowienie& z = m_zamowienia[static_cast<std::size_t>(w)];
        const bool nasRuch = (z.status() == StatusZamowienia::Nowe && z.zOddzialu() == m_wypozyczalnia.oddzial())
                             || (z.status() == StatusZamowienia::Wyslane && z.doOddzialu() == m_wypozyczalnia.oddzial());
        if (nasRuch) m_tabelaZamowien->item(w, 5)->setForeground(QColor(KOLOR_UWAGA));
    }
    odswiezPrzyciski();
}

const Sprzet* EkranOddzialy::zaznaczonySprzet() const
{
    const QString uid = zaznaczonyKlucz(m_tabelaSprzetu);
    const auto s = std::find_if(m_dostepne.begin(), m_dostepne.end(), [&uid](const auto& x) { return x->uid() == uid; });
    return s == m_dostepne.end() ? nullptr : s->get();
}

const Zamowienie* EkranOddzialy::zaznaczoneZamowienie() const
{
    const QString id = zaznaczonyKlucz(m_tabelaZamowien);
    const auto z = std::find_if(m_zamowienia.begin(), m_zamowienia.end(), [&id](const Zamowienie& x) { return x.id() == id; });
    return z == m_zamowienia.end() ? nullptr : &*z;
}

void EkranOddzialy::odswiezPrzyciski()
{
    m_zamow->setText("Zamów do nas (dopłata " + zl(m_wypozyczalnia.cennik().oplaty().zamowienie) + ")");
    m_zamow->setEnabled(m_siec && zaznaczonySprzet());
    const Zamowienie* z = zaznaczoneZamowienie();
    const bool nowe = m_siec && z && z->status() == StatusZamowienia::Nowe;
    m_wyslij->setEnabled(nowe && z->zOddzialu() == m_wypozyczalnia.oddzial());
    m_anuluj->setEnabled(nowe);
    m_przyjmij->setEnabled(m_siec && z && z->status() == StatusZamowienia::Wyslane
                           && z->doOddzialu() == m_wypozyczalnia.oddzial());
}

void EkranOddzialy::obsluzTag(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    for (std::size_t w = 0; w < m_zamowienia.size(); ++w) {
        const Zamowienie& z = m_zamowienia[w];
        if (z.uid() == u && (z.status() == StatusZamowienia::Nowe || z.status() == StatusZamowienia::Wyslane)) {
            m_tabelaZamowien->selectRow(static_cast<int>(w));
            emit komunikat("Zamówienie: " + z.sprzet()["nazwa"].toString() + " – " + statusDoWyswietlenia(z.status()), false);
            return;
        }
    }
    emit komunikat("Brak otwartego zamówienia na " + u, true);
}

// ------------------------------------------------------------------ akcje

void EkranOddzialy::zamow()
{
    const Sprzet* wybrany = zaznaczonySprzet();
    if (!wybrany) return;
    const QString uid = wybrany->uid();
    if (QMessageBox::question(this, "Zamówienie",
                              QString("Zamówić %1 z oddziału %2?\n\nDopłata klienta: %3")
                                  .arg(wybrany->nazwa(), wybrany->lokalizacja(), zl(m_wypozyczalnia.cennik().oplaty().zamowienie)))
        != QMessageBox::Yes) {
        return;
    }
    // Tuż przed zamówieniem jeszcze raz pytamy serwer – ktoś mógł tę sztukę wypożyczyć albo zamówić
    m_zamow->setEnabled(false);
    m_siec->pobierzDostepne(this, [this, uid](std::vector<std::unique_ptr<Sprzet>> sprzet, const QString& bladSieci) {
        if (!bladSieci.isEmpty()) {
            emit komunikat("Nie zamówiono: " + bladSieci, true);
            odswiezPrzyciski();
            return;
        }
        m_dostepne = std::move(sprzet);
        const auto s = std::find_if(m_dostepne.begin(), m_dostepne.end(), [&uid](const auto& x) { return x->uid() == uid; });
        QString blad = "ta sztuka nie jest już dostępna";
        if (s != m_dostepne.end() && m_wypozyczalnia.zamow(**s, nullptr, &blad)) {
            emit komunikat("Zamówiono " + (*s)->nazwa() + " z oddziału " + (*s)->lokalizacja(), false);
            m_dostepne.erase(s);
        } else {
            QMessageBox::warning(this, "Zamówienie", "Nie zamówiono: " + blad);
        }
        pokazDostepne();
    });
}

void EkranOddzialy::wyslij()
{
    const Zamowienie* z = zaznaczoneZamowienie();
    if (!z) return;
    const Zamowienie zamowienie = *z;
    QString blad;
    if (!m_wypozyczalnia.wyslijZamowienie(zamowienie, &blad)) {
        QMessageBox::warning(this, "Zamówienie", "Nie można wysłać: " + blad);
        return;
    }
    emit komunikat("Wysłano " + zamowienie.uid() + " do oddziału " + zamowienie.doOddzialu(), false);
    m_wyslij->setEnabled(false);   // lista odświeży się po synchronizacji
    m_anuluj->setEnabled(false);
}

void EkranOddzialy::przyjmij()
{
    const Zamowienie* z = zaznaczoneZamowienie();
    if (!z) return;
    const Zamowienie zamowienie = *z;
    QString blad;
    if (!m_wypozyczalnia.przyjmijDostawe(zamowienie, &blad)) {
        QMessageBox::warning(this, "Zamówienie", "Nie można przyjąć dostawy: " + blad);
        return;
    }
    emit komunikat("Przyjęto dostawę " + zamowienie.uid() + " – sprzęt można wypożyczać", false);
    m_przyjmij->setEnabled(false);
}

void EkranOddzialy::anuluj()
{
    const Zamowienie* z = zaznaczoneZamowienie();
    if (!z) return;
    const Zamowienie zamowienie = *z;
    if (QMessageBox::question(this, "Zamówienie", "Anulować zamówienie na " + zamowienie.sprzet()["nazwa"].toString() + "?")
        != QMessageBox::Yes) {
        return;
    }
    QString blad;
    if (!m_wypozyczalnia.anulujZamowienie(zamowienie, &blad)) {
        QMessageBox::warning(this, "Zamówienie", blad);
        return;
    }
    emit komunikat("Anulowano zamówienie na " + zamowienie.uid(), false);
    m_wyslij->setEnabled(false);
    m_anuluj->setEnabled(false);
}

void EkranOddzialy::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    pobierz();
}
