#include "gui/ekran_sprzet.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/okno_karty_sprzetu.h"
#include "gui/okno_sprzetu.h"
#include "logika/wypozyczalnia.h"

namespace {

enum Kolumna { KolUid, KolTyp, KolNazwa, KolCechy, KolStan, KolLokalizacja, LiczbaKolumn };

// Stany, które pracownik może ustawić ręcznie ("wypożyczony" ustawia tylko wypożyczenie)
const StanSprzetu STANY_RECZNE[] = {
    StanSprzetu::Dostepny, StanSprzetu::WTransporcie, StanSprzetu::WSerwisie,
    StanSprzetu::Uszkodzony, StanSprzetu::Zgubiony,
};

const StanSprzetu WSZYSTKIE_STANY[] = {
    StanSprzetu::Dostepny, StanSprzetu::Wypozyczony, StanSprzetu::WTransporcie,
    StanSprzetu::WSerwisie, StanSprzetu::Uszkodzony, StanSprzetu::Zgubiony,
};

QString kolorStanu(StanSprzetu stan)
{
    switch (stan) {
    case StanSprzetu::Dostepny: return "#1a7f37";
    case StanSprzetu::Wypozyczony: return "#0969da";
    case StanSprzetu::WTransporcie:
    case StanSprzetu::WSerwisie: return "#bc4c00";
    case StanSprzetu::Uszkodzony:
    case StanSprzetu::Zgubiony: return "#cf222e";
    }
    return QString();
}

}  // namespace

EkranSprzet::EkranSprzet(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    // --- Filtry ---
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Szukaj: UID, nazwa albo typ");
    m_szukaj->setClearButtonEnabled(true);

    m_filtrStanu = new QComboBox;
    m_filtrStanu->addItem("Wszystkie stany");
    for (StanSprzetu stan : WSZYSTKIE_STANY) {
        m_filtrStanu->addItem(stanDoWyswietlenia(stan), static_cast<int>(stan));
    }

    auto* filtry = new QHBoxLayout;
    filtry->addWidget(m_szukaj, 1);
    filtry->addWidget(m_filtrStanu);

    // --- Tabela ---
    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"UID", "Typ", "Nazwa", "Cechy", "Stan", "Lokalizacja"});
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabela->setSortingEnabled(true);
    m_tabela->sortByColumn(KolTyp, Qt::AscendingOrder);

    // --- Akcje ---
    m_podsumowanie = new QLabel;
    m_karta = new QPushButton("Karta i historia…");
    m_zmienStan = new QPushButton("Zmień stan…");
    m_popraw = new QPushButton("Popraw dane…");
    auto* dodaj = new QPushButton("Dodaj sprzęt…");

    auto* akcje = new QHBoxLayout;
    akcje->addWidget(m_podsumowanie, 1);
    akcje->addWidget(m_karta);
    akcje->addWidget(m_zmienStan);
    akcje->addWidget(m_popraw);
    akcje->addWidget(dodaj);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(filtry);
    uklad->addWidget(m_tabela, 1);
    uklad->addLayout(akcje);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranSprzet::odswiez);
    connect(m_filtrStanu, &QComboBox::currentIndexChanged, this, &EkranSprzet::odswiez);
    connect(m_tabela, &QTableWidget::itemSelectionChanged, this, [this] {
        m_karta->setEnabled(!zaznaczonyUid().isEmpty());
        m_zmienStan->setEnabled(!zaznaczonyUid().isEmpty());
        m_popraw->setEnabled(!zaznaczonyUid().isEmpty());
    });
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &EkranSprzet::pokazKarte);
    connect(m_karta, &QPushButton::clicked, this, &EkranSprzet::pokazKarte);
    connect(m_zmienStan, &QPushButton::clicked, this, &EkranSprzet::zmienStan);
    connect(m_popraw, &QPushButton::clicked, this, &EkranSprzet::poprawSprzet);
    connect(dodaj, &QPushButton::clicked, this, [this] { dodajSprzet(); });

    odswiez();
}

// ------------------------------------------------------------------ tabela

void EkranSprzet::odswiez()
{
    const QString poprzedni = zaznaczonyUid();
    const QString fraza = m_szukaj->text().trimmed();
    const QVariant filtr = m_filtrStanu->currentData();

    // Szerokości kolumn liczą się raz, na końcu – przy tysiącu sztuk to większość czasu
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_tabela->setSortingEnabled(false);
    m_tabela->setRowCount(0);
    int wszystkich = 0;
    int dostepnych = 0;
    for (const auto& sztuka : m_wypozyczalnia.sprzet()) {
        if (sztuka->staraNaklejka()) continue;
        ++wszystkich;
        if (sztuka->dostepny() && sztuka->lokalizacja() == m_wypozyczalnia.oddzial()) ++dostepnych;

        if (filtr.isValid() && static_cast<int>(sztuka->stan()) != filtr.toInt()) continue;
        if (!fraza.isEmpty() && !sztuka->uid().contains(fraza, Qt::CaseInsensitive)
            && !sztuka->nazwa().contains(fraza, Qt::CaseInsensitive)
            && !sztuka->typ().contains(fraza, Qt::CaseInsensitive)) {
            continue;
        }

        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        m_tabela->setItem(wiersz, KolUid, new QTableWidgetItem(sztuka->uid()));
        m_tabela->setItem(wiersz, KolTyp, new QTableWidgetItem(sztuka->typ()));
        m_tabela->setItem(wiersz, KolNazwa, new QTableWidgetItem(sztuka->nazwa()));
        m_tabela->setItem(wiersz, KolCechy, new QTableWidgetItem(sztuka->opisCech()));
        auto* stan = new QTableWidgetItem(stanDoWyswietlenia(sztuka->stan()));
        stan->setForeground(QColor(kolorStanu(sztuka->stan())));
        m_tabela->setItem(wiersz, KolStan, stan);
        m_tabela->setItem(wiersz, KolLokalizacja, new QTableWidgetItem(sztuka->lokalizacja()));
    }
    m_tabela->setSortingEnabled(true);
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolNazwa, QHeaderView::Stretch);

    m_podsumowanie->setText(QString("Sprzęt: %1 szt., dostępne: %2, pokazano: %3")
                                .arg(wszystkich)
                                .arg(dostepnych)
                                .arg(m_tabela->rowCount()));
    zaznacz(poprzedni);
    m_karta->setEnabled(!zaznaczonyUid().isEmpty());
    m_zmienStan->setEnabled(!zaznaczonyUid().isEmpty());
    m_popraw->setEnabled(!zaznaczonyUid().isEmpty());
}

void EkranSprzet::zaznacz(const QString& uid)
{
    m_tabela->clearSelection();
    for (int wiersz = 0; wiersz < m_tabela->rowCount(); ++wiersz) {
        if (m_tabela->item(wiersz, KolUid)->text() == uid) {
            m_tabela->selectRow(wiersz);
            m_tabela->scrollToItem(m_tabela->item(wiersz, KolUid));
            return;
        }
    }
}

QString EkranSprzet::zaznaczonyUid() const
{
    const QList<QTableWidgetItem*> zaznaczone = m_tabela->selectedItems();
    if (zaznaczone.isEmpty()) return QString();
    return m_tabela->item(zaznaczone.first()->row(), KolUid)->text();
}

// ------------------------------------------------------------------ skanowanie

void EkranSprzet::obsluzTag(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(u);
    if (!sztuka) {
        emit komunikat("Nieznany tag " + u + " – dodaj go jako nowy sprzęt", false);
        dodajSprzet(u);
        return;
    }

    // Filtry mogłyby ukryć zeskanowaną sztukę
    m_szukaj->blockSignals(true);
    m_szukaj->clear();
    m_szukaj->blockSignals(false);
    m_filtrStanu->blockSignals(true);
    m_filtrStanu->setCurrentIndex(0);
    m_filtrStanu->blockSignals(false);
    odswiez();
    zaznacz(u);
    emit komunikat(sztuka->nazwa() + ": " + stanDoWyswietlenia(sztuka->stan()), false);
}

// ------------------------------------------------------------------ zmiany

void EkranSprzet::zmienStan()
{
    const QString uid = zaznaczonyUid();
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid);
    if (!sztuka) return;
    if (sztuka->stan() == StanSprzetu::Wypozyczony) {
        QMessageBox::information(this, "Zmiana stanu",
                                 sztuka->nazwa() + " jest wypożyczony – stan zmieni się przy zwrocie.");
        return;
    }

    QStringList nazwy;
    int obecny = 0;
    for (StanSprzetu stan : STANY_RECZNE) {
        if (stan == sztuka->stan()) obecny = nazwy.size();
        nazwy.append(stanDoWyswietlenia(stan));
    }
    bool ok = false;
    const QString wybrany = QInputDialog::getItem(this, "Zmiana stanu",
                                                  sztuka->nazwa() + " (" + uid + ")\nNowy stan:",
                                                  nazwy, obecny, false, &ok);
    if (!ok) return;

    const StanSprzetu nowy = STANY_RECZNE[nazwy.indexOf(wybrany)];
    sztuka = m_wypozyczalnia.znajdzSprzet(uid);   // od nowa: przy otwartym okienku mogły przyjść zmiany z serwera
    if (nowy == sztuka->stan()) return;

    QString blad;
    if (!m_wypozyczalnia.zmienStan(uid, nowy, &blad)) {
        QMessageBox::warning(this, "Zmiana stanu", blad);
        return;
    }
    odswiez();
    emit komunikat(uid + ": stan zmieniony na „" + wybrany + "”", false);
    if (nowy == StanSprzetu::Dostepny) oddajRoznice(uid);
}

void EkranSprzet::oddajRoznice(const QString& uid)
{
    const Wypozyczenie* w = nullptr;
    const double najwyzej = m_wypozyczalnia.doOddania(uid, &w);
    if (najwyzej <= 0) return;
    const bool rozliczone = !w->otwarte();
    const QString id = w->id();   // przy otwartym okienku mogą przyjść zmiany z serwera

    const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
    const QString kto = klient->pelneNazwisko() + (klient->telefon().isEmpty() ? QString() : ", tel. " + klient->telefon());
    bool ok = false;
    const double kwota = QInputDialog::getDouble(
        this, "Po naprawie",
        QString("%1 (%2) – opłata za uszkodzenie: %3.\n%4\n\nIle oddać klientowi, bo naprawa kosztowała mniej? [zł]")
            .arg(kto, id, zl(najwyzej))
            .arg(w->otwarte() ? "Klient ma jeszcze resztę sprzętu, różnica wróci do niego z kaucją." : "Wypożyczenie jest już rozliczone."),
        0.0, 0.0, najwyzej, 2, &ok);
    if (!ok || kwota <= 0) return;

    QString blad;
    if (!m_wypozyczalnia.oddajRoznice(uid, kwota, &blad)) {
        QMessageBox::warning(this, "Po naprawie", "Nie zapisano: " + blad);
        return;
    }
    // Z otwartego wypożyczenia różnica wróci razem z kaucją
    if (rozliczone && !m_wypozyczalnia.dodajPlatnosc(id, -kwota, FormaPlatnosci::Gotowka, "zwrot po naprawie", &blad)) {
        QMessageBox::warning(this, "Po naprawie", "Kara jest obniżona, ale płatność się nie zapisała:\n" + blad);
    }
    emit komunikat(id + " – do oddania klientowi: " + zl(kwota), false);
}

void EkranSprzet::dodajSprzet(const QString& uid)
{
    OknoSprzetu okno(m_wypozyczalnia, uid, this);
    okno.exec();
    const QStringList dodane = okno.dodane();
    if (dodane.isEmpty()) {
        return;
    }
    odswiez();
    zaznacz(dodane.last());
    emit komunikat(dodane.size() == 1 ? "Dodano sprzęt " + dodane.first()
                                      : QString("Dodano sprzęt: %1 szt.").arg(dodane.size()), false);
}

void EkranSprzet::pokazKarte()
{
    if (const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(zaznaczonyUid())) {
        OknoKartySprzetu(m_wypozyczalnia, *sztuka, this).exec();
    }
}

void EkranSprzet::poprawSprzet()
{
    QString blad;
    const Sprzet* sztuka = m_wypozyczalnia.sprzetDoPoprawy(zaznaczonyUid(), &blad);
    if (!sztuka) {
        QMessageBox::information(this, "Dane sprzętu", blad);
        return;
    }
    const QString poprzedni = sztuka->uid();
    OknoSprzetu okno(m_wypozyczalnia, poprzedni, this);
    if (okno.exec() != QDialog::Accepted) {
        return;
    }
    odswiez();
    zaznacz(okno.uid());
    emit komunikat(okno.uid() == poprzedni ? "Zapisano dane sprzętu " + poprzedni
                                           : "Nowa naklejka " + okno.uid() + " zamiast " + poprzedni, false);
}

void EkranSprzet::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // stany mogły się zmienić przy wypożyczeniu lub zwrocie
}
