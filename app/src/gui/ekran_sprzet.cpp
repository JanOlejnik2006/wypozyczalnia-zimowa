#include "gui/ekran_sprzet.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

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
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolNazwa, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabela->setSortingEnabled(true);
    m_tabela->sortByColumn(KolTyp, Qt::AscendingOrder);

    // --- Akcje ---
    m_podsumowanie = new QLabel;
    m_zmienStan = new QPushButton("Zmień stan…");
    auto* dodaj = new QPushButton("Dodaj sprzęt…");

    auto* akcje = new QHBoxLayout;
    akcje->addWidget(m_podsumowanie, 1);
    akcje->addWidget(m_zmienStan);
    akcje->addWidget(dodaj);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(filtry);
    uklad->addWidget(m_tabela, 1);
    uklad->addLayout(akcje);

    connect(m_szukaj, &QLineEdit::textChanged, this, &EkranSprzet::odswiez);
    connect(m_filtrStanu, &QComboBox::currentIndexChanged, this, &EkranSprzet::odswiez);
    connect(m_tabela, &QTableWidget::itemSelectionChanged, this, [this] {
        m_zmienStan->setEnabled(!zaznaczonyUid().isEmpty());
    });
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &EkranSprzet::zmienStan);
    connect(m_zmienStan, &QPushButton::clicked, this, &EkranSprzet::zmienStan);
    connect(dodaj, &QPushButton::clicked, this, [this] { dodajSprzet(); });

    odswiez();
}

// ------------------------------------------------------------------ tabela

void EkranSprzet::odswiez()
{
    const QString poprzedni = zaznaczonyUid();
    const QString fraza = m_szukaj->text().trimmed();
    const QVariant filtr = m_filtrStanu->currentData();

    m_tabela->setSortingEnabled(false);
    m_tabela->setRowCount(0);
    int dostepnych = 0;
    for (const auto& sztuka : m_wypozyczalnia.sprzet()) {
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

    m_podsumowanie->setText(QString("Sprzęt: %1 szt., dostępne: %2, pokazano: %3")
                                .arg(m_wypozyczalnia.sprzet().size())
                                .arg(dostepnych)
                                .arg(m_tabela->rowCount()));
    zaznacz(poprzedni);
    m_zmienStan->setEnabled(!zaznaczonyUid().isEmpty());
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
    if (nowy == sztuka->stan()) return;

    QString blad;
    if (!m_wypozyczalnia.zmienStan(uid, nowy, &blad)) {
        QMessageBox::warning(this, "Zmiana stanu", blad);
        return;
    }
    odswiez();
    emit komunikat(uid + ": stan zmieniony na „" + wybrany + "”", false);
}

void EkranSprzet::dodajSprzet(const QString& uid)
{
    QDialog okno(this);
    okno.setWindowTitle("Nowy sprzęt");

    auto* poleUid = new QLineEdit(uid);
    poleUid->setPlaceholderText("zeskanuj naklejkę albo wpisz, np. 6CB3DC42");
    auto* typ = new QComboBox;
    typ->addItems(m_wypozyczalnia.cennik().typy());
    auto* nazwa = new QLineEdit;
    auto* cechy = new QLineEdit;
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto podpowiedz = [typ, cechy] {
        cechy->setPlaceholderText("np. " + wzorCech(typ->currentText()));
    };
    podpowiedz();
    connect(typ, &QComboBox::currentIndexChanged, &okno, podpowiedz);

    auto* uklad = new QFormLayout(&okno);
    uklad->addRow("UID naklejki:", poleUid);
    uklad->addRow("Typ:", typ);
    uklad->addRow("Nazwa:", nazwa);
    uklad->addRow("Cechy:", cechy);
    uklad->addRow(przyciski);
    if (!uid.isEmpty()) nazwa->setFocus();
    connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);

    // Okno zostaje otwarte, dopóki dane są błędne
    QString dodanyUid;
    connect(przyciski, &QDialogButtonBox::accepted, &okno, [&] {
        const QString u = poleUid->text().trimmed().toUpper();
        // Fabryka tworzy właściwą klasę pochodną, a ta sama odczytuje swoje cechy
        std::unique_ptr<Sprzet> nowy = Sprzet::utworz(typ->currentText(), u, nazwa->text().trimmed());
        if (!nowy) {
            QMessageBox::warning(&okno, "Nowy sprzęt", "Wybierz typ sprzętu.");
            return;
        }
        if (!nowy->ustawCechy(cechy->text().trimmed())) {
            QMessageBox::warning(&okno, "Nowy sprzęt",
                                 "Złe cechy. Wzór dla typu " + typ->currentText() + ": "
                                     + wzorCech(typ->currentText()));
            return;
        }
        QString blad;
        if (!m_wypozyczalnia.dodajSprzet(std::move(nowy), &blad)) {
            QMessageBox::warning(&okno, "Nowy sprzęt", blad);
            return;
        }
        dodanyUid = u;
        okno.accept();
    });
    if (okno.exec() != QDialog::Accepted) {
        return;
    }

    odswiez();
    zaznacz(dodanyUid);
    emit komunikat("Dodano sprzęt " + dodanyUid, false);
}

void EkranSprzet::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();   // stany mogły się zmienić przy wypożyczeniu lub zwrocie
}
