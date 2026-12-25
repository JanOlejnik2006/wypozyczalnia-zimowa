#include "gui/ekran_rezerwacje.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>

#include "dane/siec_oddzialow.h"
#include "dokumenty/lista_wydan.h"
#include "gui/kwota.h"
#include "gui/okno_kalendarza.h"
#include "gui/okno_odkladania.h"
#include "gui/okno_rezerwacji.h"
#include "gui/wyglad.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_SZARY = "#6e7781";
const char* KOLOR_UWAGA = "#bc4c00";

enum Kolumna { KolNumer, KolOdbior, KolZwrot, KolKlient, KolTelefon, KolSprzet, KolCena, KolUwagi, LiczbaKolumn };

QString dzien(const QDate& data)
{
    return QLocale(QLocale::Polish).toString(data, "ddd d.MM");   // „pt. 25.12”
}

}  // namespace

EkranRezerwacje::EkranRezerwacje(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    m_stan = new QLabel;
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: nazwisko, telefon albo numer rezerwacji");
    m_szukaj->setClearButtonEnabled(true);
    auto* odswiez = new QPushButton("Odśwież");
    auto* gora = new QHBoxLayout;
    gora->addWidget(m_stan, 1);
    m_nowa = new QPushButton("Rezerwacja przez telefon…");
    auto* kalendarz = new QPushButton("Kalendarz…");
    auto* jutro = new QPushButton("Lista na jutro (PDF)");
    for (QPushButton* przycisk : {m_nowa, kalendarz, jutro, odswiez}) gora->addWidget(przycisk);

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"Numer", "Odbiór", "Zwrot", "Klient", "Telefon", "Sprzęt", "Cena", "Uwagi"});
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::ExtendedSelection);

    m_anuluj = new QPushButton("Anuluj rezerwację…");
    m_anuluj->setToolTip("Kilka naraz: zaznacz je z Shiftem albo Ctrl (na Macu Cmd)");
    m_wydaj = new QPushButton("Wydaj sprzęt");
    m_wydaj->setDefault(true);
    m_zmien = new QPushButton("Zmień termin lub sprzęt…");
    m_odloz = new QPushButton("Odłóż sprzęt…");
    auto* akcje = new QHBoxLayout;
    akcje->addWidget(m_odloz);
    akcje->addWidget(m_zmien);
    akcje->addStretch();
    akcje->addWidget(m_anuluj);
    akcje->addWidget(m_wydaj);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(gora);
    uklad->addWidget(m_szukaj);
    uklad->addWidget(m_tabela, 1);
    uklad->addLayout(akcje);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranRezerwacje::filtruj);
    connect(odswiez, &QPushButton::clicked, this, &EkranRezerwacje::pobierz);
    connect(m_tabela, &QTableWidget::itemSelectionChanged, this, &EkranRezerwacje::odswiezPrzyciski);
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &EkranRezerwacje::wydajZaznaczona);
    connect(m_wydaj, &QPushButton::clicked, this, &EkranRezerwacje::wydajZaznaczona);
    connect(m_anuluj, &QPushButton::clicked, this, &EkranRezerwacje::anulujZaznaczone);
    connect(m_nowa, &QPushButton::clicked, this, &EkranRezerwacje::dodajTelefoniczna);
    connect(m_zmien, &QPushButton::clicked, this, &EkranRezerwacje::zmienZaznaczona);
    connect(m_odloz, &QPushButton::clicked, this, &EkranRezerwacje::odlozSprzet);
    connect(kalendarz, &QPushButton::clicked, this, [this] { OknoKalendarza(m_wypozyczalnia, this).exec(); });
    connect(jutro, &QPushButton::clicked, this, [this] {
        QString blad;
        if (!ListaWydan::pokaz(m_wypozyczalnia, m_wypozyczalnia.zegar().dzis().addDays(1), &blad)) QMessageBox::warning(this, "Lista na jutro", blad);
    });
    // Zmiana daty (symulacja czasu) zmienia, które rezerwacje są na dziś
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranRezerwacje::pokaz);
    ustawSiec(nullptr);
}

void EkranRezerwacje::ustawSiec(SiecOddzialow* siec)
{
    m_siec = siec;
    m_stan->setText(siec ? QString()
                         : QString("<span style='color:%1'>Serwer wyłączony – ten ekran działa tylko online</span>").arg(KOLOR_BLAD));
    odswiezPrzyciski();
}

void EkranRezerwacje::pobierz()
{
    if (!m_siec) return;
    m_siec->pobierzRezerwacje(this, [this](const QList<Rezerwacja>& rezerwacje, const QString& blad) {
        if (!blad.isEmpty()) {   // zostaje poprzednia lista
            m_stan->setText(QString("<span style='color:%1'>Nie udało się pobrać rezerwacji: %2</span>")
                                .arg(KOLOR_BLAD, blad.toHtmlEscaped()));
            return;
        }
        m_wypozyczalnia.ustawRezerwacje(rezerwacje);
        m_pobrano = QTime::currentTime();
        pokaz();
    });
}

void EkranRezerwacje::pokaz()
{
    QSet<QString> wybrane;
    for (const Rezerwacja& r : zaznaczone()) wybrane << r.id();
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const QStringList zagrozone = m_wypozyczalnia.zagrozoneRezerwacje();
    int naDzisiaj = 0;

    m_tabela->blockSignals(true);
    m_tabela->clearSelection();
    m_tabela->setCurrentCell(-1, -1);
    m_tabela->setRowCount(0);
    for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
        const bool dzisiaj = r.dataOd() == dzis;
        naDzisiaj += dzisiaj ? 1 : 0;
        QStringList uwagi;
        if (zagrozone.contains(r.id())) uwagi << "⚠ zabraknie sprzętu";
        if (const qsizetype odlozone = m_wypozyczalnia.zaplecze().odlozone(r.id()).size()) {
            uwagi << QString("odłożone %1 z %2").arg(odlozone).arg(r.pozycje().size());
        }
        const QStringList komorki{r.id(), (dzisiaj ? "dziś" : dzien(r.dataOd())) + (r.godzina().isValid() ? r.godzina().toString(" HH:mm") : QString()),
                                  dzien(r.dataDo()), r.klient().pelneNazwisko(), r.klient().telefon(), r.opisSprzetu(), zl(r.cena()),
                                  uwagi.join(", ")};
        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        for (int kolumna = 0; kolumna < LiczbaKolumn; ++kolumna) {
            auto* komorka = new QTableWidgetItem(komorki[kolumna]);
            const bool zabraknie = kolumna == KolUwagi && zagrozone.contains(r.id());
            if (zabraknie || (kolumna == KolOdbior && dzisiaj)) komorka->setForeground(QColor(KOLOR_UWAGA));
            if (zabraknie) komorka->setToolTip("Zadzwoń do klienta: zaproponuj podobny sprzęt, inny oddział albo termin");
            m_tabela->setItem(wiersz, kolumna, komorka);
        }
        if (wybrane.contains(r.id())) {
            m_tabela->selectionModel()->select(m_tabela->model()->index(wiersz, 0),
                                               QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
    }
    m_tabela->blockSignals(false);
    Wyglad::dopasujKolumny(m_tabela, "rezerwacje", KolSprzet);
    filtruj();

    if (m_pobrano.isValid()) {
        const qsizetype ile = m_wypozyczalnia.rezerwacje().size();
        m_stan->setText(QString("<span style='color:%1'>%2 · dane z serwera z %3</span>")
                            .arg(KOLOR_SZARY, ile == 0 ? QString("Nikt nie czeka na odbiór")
                                                       : QString("Czeka na odbiór: %1, w tym dziś: %2").arg(ile).arg(naDzisiaj),
                                 m_pobrano.toString("HH:mm:ss")));
    }
    emit naDzis(naDzisiaj);
}

void EkranRezerwacje::filtruj()
{
    const QString fraza = m_szukaj->text().simplified();
    const QString cyfry = QString(fraza).remove(' ');
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        const QString telefon = m_tabela->item(wiersz, KolTelefon)->text().remove(' ');
        const bool pasuje = m_tabela->item(wiersz, KolNumer)->text().contains(fraza, Qt::CaseInsensitive)
                         || m_tabela->item(wiersz, KolKlient)->text().contains(fraza, Qt::CaseInsensitive)
                         || telefon.contains(cyfry);
        m_tabela->setRowHidden(wiersz, !pasuje);
    }
    // Ukryty wiersz nie może zostać zaznaczony – „Wydaj” dotyczyłoby rezerwacji, której nie widać
    for (const QModelIndex& wiersz : m_tabela->selectionModel()->selectedRows()) {
        if (m_tabela->isRowHidden(wiersz.row())) {
            m_tabela->selectionModel()->select(wiersz, QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
        }
    }
    odswiezPrzyciski();
}

void EkranRezerwacje::odswiezPrzyciski()
{
    const bool mozna = m_siec && zaznaczona();
    m_wydaj->setEnabled(mozna);
    const qsizetype ile = zaznaczone().size();
    m_anuluj->setEnabled(m_siec && ile > 0);
    m_anuluj->setText(ile > 1 ? QString("Anuluj zaznaczone (%1)…").arg(ile) : QString("Anuluj rezerwację…"));
    m_zmien->setEnabled(mozna);
    m_odloz->setEnabled(mozna);
    m_nowa->setEnabled(m_siec != nullptr);
}

QList<Rezerwacja> EkranRezerwacje::zaznaczone() const
{
    QSet<QString> numery;
    for (const QModelIndex& wiersz : m_tabela->selectionModel()->selectedRows(KolNumer)) {
        if (!m_tabela->isRowHidden(wiersz.row())) numery << wiersz.data().toString();
    }
    QList<Rezerwacja> wynik;
    for (const Rezerwacja& r : m_wypozyczalnia.rezerwacje()) {
        if (numery.contains(r.id())) wynik << r;
    }
    return wynik;
}

const Rezerwacja* EkranRezerwacje::zaznaczona() const
{
    const QList<Rezerwacja> wybrane = zaznaczone();
    if (wybrane.size() != 1) return nullptr;
    const QList<Rezerwacja>& lista = m_wypozyczalnia.rezerwacje();
    const auto znaleziona = std::find_if(lista.begin(), lista.end(), [&](const Rezerwacja& r) { return r.id() == wybrane.first().id(); });
    return znaleziona == lista.end() ? nullptr : &*znaleziona;
}

// ------------------------------------------------------------------ akcje

void EkranRezerwacje::wydajZaznaczona()
{
    const Rezerwacja* wybrana = zaznaczona();
    if (!wybrana) return;
    const Rezerwacja rezerwacja = *wybrana;   // lista może się odświeżyć, gdy czekamy na odpowiedź
    if (rezerwacja.dataOd() != m_wypozyczalnia.zegar().dzis()
        && QMessageBox::question(this, "Rezerwacja " + rezerwacja.id(),
                                 "Odbiór jest zaplanowany na " + dzien(rezerwacja.dataOd()) + ". Wydać sprzęt już dzisiaj?")
               != QMessageBox::Yes) {
        return;
    }
    emit wydaj(rezerwacja);
}

void EkranRezerwacje::anulujZaznaczone()
{
    constexpr int NAJWYZEJ_NA_LISCIE = 12;
    const QList<Rezerwacja> wybrane = zaznaczone();
    if (wybrane.isEmpty()) return;
    QStringList numery, opisy;
    for (const Rezerwacja& r : wybrane) {
        numery << r.id();
        if (opisy.size() < NAJWYZEJ_NA_LISCIE) {
            opisy << QString("%1: %2, tel. %3, %4").arg(r.id(), r.klient().pelneNazwisko(), r.klient().telefon(), r.opisSprzetu());
        }
    }
    if (wybrane.size() > opisy.size()) opisy << QString("…i jeszcze %1").arg(wybrane.size() - opisy.size());
    const QString tytul = wybrane.size() == 1 ? "Rezerwacja " + numery.first() : QString("Rezerwacje: %1").arg(wybrane.size());
    QMessageBox pytanie(QMessageBox::Question, tytul,
                        (wybrane.size() == 1 ? "Anulować tę rezerwację?\n\n" : QString("Anulować te rezerwacje (%1)?\n\n").arg(wybrane.size()))
                            + opisy.join('\n')
                            + "\n\nKlient zobaczy to na swoim koncie, ale nie dostanie wiadomości – zadzwoń do niego.",
                        QMessageBox::Yes | QMessageBox::No, this);
    pytanie.setTextFormat(Qt::PlainText);   // nazwisko wpisał klient
    pytanie.setDefaultButton(QMessageBox::No);
    if (pytanie.exec() != QMessageBox::Yes || !m_siec) return;
    m_siec->anulujRezerwacje(numery, this, [this, tytul, ile = numery.size()](const QStringList& anulowane, const QString& blad) {
        if (!blad.isEmpty()) {
            QMessageBox::warning(this, tytul, "Nie anulowano: " + blad);
        } else if (anulowane.size() < ile) {
            QMessageBox::warning(this, tytul, QString("Anulowano %1 z %2. Pozostałe już nie czekają na odbiór.").arg(anulowane.size()).arg(ile));
        } else {
            emit komunikat("Anulowano: " + anulowane.join(", "), false);
        }
        pobierz();
    });
}

void EkranRezerwacje::dodajTelefoniczna()
{
    OknoRezerwacji okno(m_wypozyczalnia, nullptr, this);
    if (okno.exec() != QDialog::Accepted || !m_siec) return;
    m_siec->dodajRezerwacje(okno.dane(), this, [this](const QString& id, const QString& blad) {
        poZapisie(id, blad, "Zapisano rezerwację " + id);
    });
}

void EkranRezerwacje::zmienZaznaczona()
{
    const Rezerwacja* wybrana = zaznaczona();
    if (!wybrana) return;
    const Rezerwacja stara = *wybrana;
    OknoRezerwacji okno(m_wypozyczalnia, &stara, this);
    if (okno.exec() != QDialog::Accepted || !m_siec) return;
    m_siec->zmienRezerwacje(stara, okno.dane(), this, [this](const QString& id, const QString& blad) {
        poZapisie(id, blad, "Zmieniono rezerwację " + id + ". Klient nie dostanie wiadomości, więc potwierdź mu to przez telefon");
    });
}

void EkranRezerwacje::poZapisie(const QString& id, const QString& blad, const QString& opis)
{
    if (blad.isEmpty()) {
        emit komunikat(opis, false);
    } else {
        QMessageBox::warning(this, "Rezerwacja " + id, "Nie zapisano: " + blad);
    }
    pobierz();
}

void EkranRezerwacje::odlozSprzet()
{
    const Rezerwacja* wybrana = zaznaczona();
    if (!wybrana) return;
    OknoOdkladania(m_wypozyczalnia, *wybrana, this).exec();
    pokaz();
}

void EkranRezerwacje::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    pokaz();   // stan sprzętu mógł się zmienić na innym ekranie
    pobierz();
}
