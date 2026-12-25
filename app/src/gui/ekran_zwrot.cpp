#include "gui/ekran_zwrot.h"

#include <QCompleter>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "dane/siec_oddzialow.h"
#include "dokumenty/dokument.h"
#include "gui/cofanie.h"
#include "gui/kwota.h"
#include "gui/okno_obnizki.h"
#include "gui/okno_przedluzenia.h"
#include "gui/okno_przedluzenia_kilku.h"
#include "gui/okno_serii_zwrotow.h"
#include "gui/okno_wymiany.h"
#include "gui/okno_zwrotu_obcego.h"
#include "gui/oplata_uszkodzenia.h"
#include "gui/pasek_platnosci.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_OK = "#1a7f37";
const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#6e7781";

enum Kolumna { KolZwrot, KolUid, KolNazwa, KolCena, KolStatus, KolUszkodzony, KolKara, LiczbaKolumn };

// Pole do zaznaczania w tabeli
QTableWidgetItem* poleWyboru(bool zaznaczone)
{
    auto* pole = new QTableWidgetItem;
    pole->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    pole->setCheckState(zaznaczone ? Qt::Checked : Qt::Unchecked);
    return pole;
}

}  // namespace

EkranZwrot::EkranZwrot(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    auto* uklad = new QVBoxLayout(this);

    // --- Bez skanu: listę podpowiedzi układa szukajBezSkanu(), QCompleter tylko ją pokazuje ---
    m_szukaj = new QLineEdit;
    m_szukaj->setPlaceholderText("Bez skanu: nazwisko, telefon albo numer wypożyczenia");
    m_szukaj->setClearButtonEnabled(true);
    m_znalezione = new QStandardItemModel(this);
    auto* podpowiedzi = new QCompleter(m_znalezione, this);
    podpowiedzi->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    podpowiedzi->setMaxVisibleItems(12);
    m_szukaj->setCompleter(podpowiedzi);
    auto* seria = new QPushButton("Seria zwrotów…");
    seria->setToolTip("Sprzęt wielu klientów naraz, np. po zamknięciu stoku");
    auto* kilka = new QPushButton("Przedłuż kilka…");
    auto* gora = new QHBoxLayout;
    gora->addWidget(m_szukaj, 1);
    gora->addWidget(seria);
    gora->addWidget(kilka);
    uklad->addLayout(gora);
    connect(seria, &QPushButton::clicked, this, &EkranZwrot::seriaZwrotow);
    connect(kilka, &QPushButton::clicked, this, &EkranZwrot::przedluzKilka);

    // --- Wypożyczenie zeskanowanej sztuki ---
    auto* grupa = new QGroupBox("Wypożyczenie");
    auto* ukladGrupy = new QVBoxLayout(grupa);
    m_naglowek = new QLabel;
    m_naglowek->setTextFormat(Qt::RichText);
    m_szczegoly = new QLabel;
    m_szczegoly->setTextFormat(Qt::RichText);
    ukladGrupy->addWidget(m_naglowek);
    ukladGrupy->addWidget(m_szczegoly);

    m_tabela = new QTableWidget(0, LiczbaKolumn);
    m_tabela->setHorizontalHeaderLabels({"Zwrot", "UID", "Sprzęt", "Cena", "Status", "Uszkodzony", "Kara"});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(KolNazwa, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionMode(QAbstractItemView::NoSelection);
    ukladGrupy->addWidget(m_tabela, 1);

    m_brakuje = new QLabel;
    m_brakuje->setWordWrap(true);
    m_brakuje->setStyleSheet(QString("color: %1; font-size: 20px; font-weight: bold;").arg(KOLOR_UWAGA));
    m_brakuje->hide();
    ukladGrupy->addWidget(m_brakuje);

    m_zapowiedz = new QLabel;
    m_zapowiedz->setTextFormat(Qt::RichText);
    m_zapowiedz->setWordWrap(true);
    ukladGrupy->addWidget(m_zapowiedz);
    m_platnosc = new PasekPlatnosci;
    m_platnosc->hide();
    ukladGrupy->addWidget(m_platnosc);

    // --- Akcje ---
    auto* akcje = new QHBoxLayout;
    m_calosc = new QPushButton("Oddaje wszystko, bez uszkodzeń");
    m_wszystkie = new QPushButton("Zaznacz wszystkie");
    m_zwroc = new QPushButton("Zwróć zaznaczone");
    m_zwroc->setDefault(true);
    m_zgubiony = new QPushButton("Zgłoś zgubienie…");
    m_wymien = new QPushButton("Wymień…");
    m_wymien->setToolTip("Zaznacz jedną sztukę: klient dostanie inną tego samego rodzaju, np. większe buty");
    m_obniz = new QPushButton("Obniż karę…");
    m_obniz->setToolTip("Gdy spóźnienie nie było z winy klienta");
    m_przedluz = new QPushButton("Przedłuż…");
    m_dokument = new QPushButton("Umowa (PDF)");
    akcje->addWidget(m_calosc);
    akcje->addWidget(m_wszystkie);
    akcje->addWidget(m_zwroc);
    akcje->addWidget(m_zgubiony);
    akcje->addWidget(m_wymien);
    akcje->addWidget(m_obniz);
    akcje->addStretch();
    akcje->addWidget(m_przedluz);
    akcje->addWidget(m_dokument);
    ukladGrupy->addLayout(akcje);
    uklad->addWidget(grupa, 1);

    // --- Rozliczenie ostatniej operacji ---
    auto* grupaWyniku = new QGroupBox("Rozliczenie");
    auto* ukladWyniku = new QHBoxLayout(grupaWyniku);
    m_wynik = new QLabel;
    m_wynik->setTextFormat(Qt::RichText);
    m_wynik->setWordWrap(true);
    ukladWyniku->addWidget(m_wynik, 1);
    m_cofnij = new QPushButton("Cofnij");
    m_cofnij->setToolTip("Cofa ostatni zwrot, przedłużenie albo wypożyczenie");
    ukladWyniku->addWidget(m_cofnij);
    connect(m_cofnij, &QPushButton::clicked, this, &EkranZwrot::cofnij);
    connect(m_calosc, &QPushButton::clicked, this, &EkranZwrot::zwrocWszystko);
    uklad->addWidget(grupaWyniku);

    // Kliknięcie pola „Zwrot” / „Uszkodzony” – zapamiętanie zaznaczenia
    connect(m_tabela, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* pole) {
        if (pole->column() != KolZwrot && pole->column() != KolUszkodzony) return;
        const QString uid = m_tabela->item(pole->row(), KolUid)->text();
        const bool zaznaczone = pole->checkState() == Qt::Checked;
        // Nie przebudowywać tabeli i nie otwierać okienka w trakcie jej sygnału
        if (pole->column() == KolUszkodzony && zaznaczone) {
            QTimer::singleShot(0, this, [this, uid] { oznaczUszkodzony(uid); });
            return;
        }
        if (pole->column() == KolZwrot && zaznaczone) {
            m_doZwrotu.insert(uid);
        } else {
            m_uszkodzone.remove(uid);
            if (pole->column() == KolZwrot) m_doZwrotu.remove(uid);
        }
        QTimer::singleShot(0, this, &EkranZwrot::odswiez);
    });
    connect(m_szukaj, &QLineEdit::textEdited, this, &EkranZwrot::szukajBezSkanu);
    connect(podpowiedzi, qOverload<const QModelIndex&>(&QCompleter::activated), this, [this](const QModelIndex& wybrane) {
        otworz(wybrane.data(Qt::UserRole).toString());
    });
    connect(m_szukaj, &QLineEdit::returnPressed, this, [this] {
        if (m_znalezione->rowCount() == 1) otworz(m_znalezione->item(0)->data(Qt::UserRole).toString());
    });
    connect(m_wszystkie, &QPushButton::clicked, this, &EkranZwrot::zaznaczWszystkie);
    connect(m_zwroc, &QPushButton::clicked, this, &EkranZwrot::zwroc);
    connect(m_zgubiony, &QPushButton::clicked, this, &EkranZwrot::zglosZgubienie);
    connect(m_wymien, &QPushButton::clicked, this, &EkranZwrot::wymien);
    connect(m_obniz, &QPushButton::clicked, this, &EkranZwrot::obnizKare);
    connect(m_przedluz, &QPushButton::clicked, this, &EkranZwrot::przedluz);
    connect(m_dokument, &QPushButton::clicked, this, &EkranZwrot::pokazDokument);
    connect(&m_wypozyczalnia.zegar(), &Zegar::zmieniono, this, &EkranZwrot::odswiez);

    wyczysc();
}

// ------------------------------------------------------------------ skan i widok

void EkranZwrot::obsluzTag(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(u);
    const Wypozyczenie* w = sztuka ? m_wypozyczalnia.wypozyczenieSprzetu(u) : nullptr;
    if (!w) {
        const QString opis = sztuka ? sztuka->nazwa() + " nie jest wypożyczony (" + stanDoWyswietlenia(sztuka->stan()) + ")"
                                    : "Nieznany tag " + u;
        // Leży u nas i jest dostępny – nie ma czego szukać
        if (sztuka && sztuka->dostepny() && sztuka->lokalizacja() == m_wypozyczalnia.oddzial()) {
            emit komunikat(opis, true);
        } else {
            szukajWInnychOddzialach(u, opis);
        }
        return;
    }
    // Kolejne skany z tego samego wypożyczenia dokładają się do zaznaczonych
    if (w->id() != m_idWypozyczenia) {
        ustawWypozyczenie(w->id());
    }
    m_doZwrotu.insert(u);
    odswiez();
    emit komunikat(QString("Do zwrotu: %1 (zaznaczone: %2 z %3)")
                       .arg(sztuka->nazwa()).arg(zaznaczone().size()).arg(w->liczbaNiezwroconych()),
                   false);
}

void EkranZwrot::szukajBezSkanu(const QString& fraza)
{
    m_znalezione->clear();
    if (fraza.trimmed().isEmpty()) return;
    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    for (const Wypozyczenie* w : m_wypozyczalnia.szukajOtwartych(fraza)) {
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        QString opis = klient->pelneNazwisko();
        if (!klient->telefon().isEmpty()) opis += "  ·  " + klient->telefon();
        opis += "  ·  " + w->id() + "  ·  do " + w->opisTerminu();
        if (w->przeterminowane(dzis)) opis += "  ⚠";
        auto* pozycja = new QStandardItem(opis);
        pozycja->setData(w->id(), Qt::UserRole);
        m_znalezione->appendRow(pozycja);
    }
    if (m_znalezione->rowCount() == 0) emit komunikat("Nie ma otwartego wypożyczenia: " + fraza.trimmed(), true);
}

void EkranZwrot::otworz(const QString& id)
{
    if (id != m_idWypozyczenia) {
        ustawWypozyczenie(id);
    }
    odswiez();
    m_znalezione->clear();
    QTimer::singleShot(0, m_szukaj, &QLineEdit::clear);   // QCompleter wpisuje wybrany opis dopiero po tym sygnale
    emit komunikat("Wypożyczenie " + id, false);
}

bool EkranZwrot::pusty() const
{
    return m_idWypozyczenia.isEmpty();
}

void EkranZwrot::ustawSiec(SiecOddzialow* siec)
{
    m_siec = siec;
}

void EkranZwrot::szukajWInnychOddzialach(const QString& uid, const QString& gdyBrak)
{
    if (!m_siec) {
        emit komunikat(gdyBrak, true);
        return;
    }
    if (m_szukanie) return;
    m_szukanie = true;
    emit komunikat("Sprawdzam " + uid + " w innych oddziałach…", false);
    m_siec->znajdzWypozyczenie(uid, this, [this, uid, gdyBrak](std::unique_ptr<ObceWypozyczenie> obce, const QString& blad) {
        if (obce && isVisible()) {
            zwrocObce(*obce, uid);
        } else if (!obce) {
            emit komunikat(blad.isEmpty() ? gdyBrak : gdyBrak + "; inne oddziały: " + blad, true);
        }
        m_szukanie = false;
    });
}

void EkranZwrot::zwrocObce(ObceWypozyczenie& obce, const QString& uid)
{
    emit komunikat("Sprzęt z wypożyczenia " + obce.wypozyczenie().id(), false);
    OknoZwrotuObcego okno(m_wypozyczalnia, obce, uid, this);
    if (okno.exec() != QDialog::Accepted) return;

    QStringList linie;
    Wypozyczalnia::WynikZwrotu ostatni;
    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, QString());   // zwrotu z innego oddziału nie da się cofnąć
    for (const OknoZwrotuObcego::Wybor& wybor : okno.wybrane()) {
        const QString nazwa = obce.sprzet(wybor.uid)->nazwa();
        Wypozyczalnia::WynikZwrotu wynik;
        QString blad;
        if (!m_wypozyczalnia.zwrocObce(obce, wybor.uid, wybor.uszkodzony, &wynik, &blad, wybor.oplata)) {
            QMessageBox::warning(this, "Zwrot", "Nie udało się przyjąć zwrotu: " + nazwa + "\n" + blad);
            emit komunikat(blad, true);
            break;
        }
        linie << liniaSztuki(nazwa, wybor.uszkodzony ? "zwrócony uszkodzony" : "zwrócony", wynik);
        ostatni = wynik;
    }
    if (linie.isEmpty()) return;
    if (ostatni.wszystkoZwrocone) {
        QString blad;
        if (!m_wypozyczalnia.dodajPlatnosc(ostatni.idWypozyczenia, -ostatni.rozliczenie, okno.forma(), "rozliczenie kaucji", &blad)) {
            QMessageBox::warning(this, "Zwrot", "Zwrot jest zapisany, ale płatność nie:\n" + blad);
        }
    }
    ustawWypozyczenie(QString());   // u góry nie zostaje poprzednie, własne wypożyczenie
    pokazWynik(linie, ostatni, &obce.wypozyczenie());
    emit komunikat(QString("Przyjęto zwrot z oddziału %1: %2 szt.").arg(obce.wypozyczenie().oddzial()).arg(linie.size()), false);
    odswiez();
}

void EkranZwrot::wyczysc()
{
    ustawWypozyczenie(QString());
    m_szukaj->clear();
    m_znalezione->clear();
    m_wynik->setText(QString("<span style='color:%1'>Tu pojawi się rozliczenie po zwrocie.</span>").arg(KOLOR_SZARY));
    odswiez();
}

void EkranZwrot::ustawWypozyczenie(const QString& id)
{
    m_idWypozyczenia = id;
    m_doZwrotu.clear();
    m_uszkodzone.clear();
    m_usterki.clear();
    m_platnosc->wyczysc();
    m_obnizone.clear();
    m_powod.clear();
}

double EkranZwrot::zaSpoznienie(const QString& uid) const
{
    return m_obnizone.value(uid, Wypozyczalnia::Z_CENNIKA);
}

Wypozyczalnia::WynikZwrotu EkranZwrot::koszt(const QString& uid) const
{
    const bool uszkodzony = m_uszkodzone.contains(uid);
    return m_wypozyczalnia.kosztZwrotu(uid, uszkodzony ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny,
                                       m_uszkodzone.value(uid), zaSpoznienie(uid));
}

QStringList EkranZwrot::zaznaczone() const
{
    QStringList wynik;
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (!w) return wynik;
    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (!p.zwrocona() && m_doZwrotu.contains(p.uid())) wynik << p.uid();
    }
    return wynik;
}

void EkranZwrot::zaznaczWszystkie()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (!w) return;
    // Drugie kliknięcie, gdy wszystko zaznaczone – odznacza
    const bool wszystkie = zaznaczone().size() == w->liczbaNiezwroconych();
    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (p.zwrocona()) continue;
        if (wszystkie) {
            m_doZwrotu.remove(p.uid());
            m_uszkodzone.remove(p.uid());
        } else {
            m_doZwrotu.insert(p.uid());
        }
    }
    odswiez();
}

void EkranZwrot::oznaczUszkodzony(const QString& uid)
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid);
    if (w && sztuka) {
        OknoOplaty okno(*sztuka, m_wypozyczalnia.cennik(), m_wypozyczalnia.strategia(w->taryfa()).karaZaUszkodzenie(*sztuka), this);
        if (okno.exec() == QDialog::Accepted) {
            m_uszkodzone.insert(uid, okno.kwota());
            m_usterki.insert(uid, okno.usterka());
            m_doZwrotu.insert(uid);   // uszkodzony = też do zwrotu
        }
    }
    odswiez();
}

void EkranZwrot::odswiez()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    m_cofnij->setEnabled(!m_wypozyczalnia.doCofniecia().isEmpty());
    m_brakuje->hide();
    m_platnosc->hide();
    m_tabela->blockSignals(true);
    m_tabela->setRowCount(0);

    if (!w) {
        m_naglowek->setText("<h3>Zeskanuj sprzęt, który klient oddaje, albo znajdź wypożyczenie wyżej</h3>");
        m_szczegoly->clear();
        m_zapowiedz->clear();
        for (QPushButton* p : {m_calosc, m_wszystkie, m_zwroc, m_zgubiony, m_wymien, m_obniz, m_przedluz, m_dokument}) {
            p->setEnabled(false);
        }
        m_zwroc->setText("Zwróć zaznaczone");
        m_tabela->blockSignals(false);
        return;
    }

    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
    QString klientOpis = klient ? klient->pelneNazwisko().toHtmlEscaped() : w->idKlienta();
    if (klient && !klient->telefon().isEmpty()) klientOpis += ", tel. " + klient->telefon();
    m_naglowek->setText(QString("<h3>%1 &nbsp;·&nbsp; %2</h3>").arg(w->id(), klientOpis));

    QString termin;
    if (!w->otwarte()) {
        termin = QString("<span style='color:%1'><b>zamknięte</b></span>").arg(KOLOR_OK);
    } else if (w->przeterminowane(dzis)) {
        termin = QString("<span style='color:%1'><b>spóźnienie %2 dni</b></span>")
                     .arg(KOLOR_BLAD).arg(w->dniSpoznienia(dzis));
    } else if (const int godziny = w->godzinySpoznienia(m_wypozyczalnia.zegar().teraz()); godziny > 0) {
        termin = QString("<span style='color:%1'><b>po terminie %2 godz.</b></span>").arg(KOLOR_BLAD).arg(godziny);
    } else {
        termin = QString("<span style='color:%1'>w terminie</span>").arg(KOLOR_OK);
    }
    m_szczegoly->setText(QString("Od %1 do %2 (%3, %4) &nbsp;·&nbsp; %5 &nbsp;·&nbsp; kaucja %6")
                             .arg(w->poczatek().toString(w->godziny() > 0 ? "dd.MM.yyyy HH:mm" : "dd.MM.yyyy"),
                                  w->opisTerminu(), w->opisOkresu(),
                                  m_wypozyczalnia.strategia(w->taryfa()).nazwa().toLower(), termin, zl(w->kaucja()))
                         + (w->pracownik().isEmpty() ? QString()
                                                     : " &nbsp;·&nbsp; wydał(a): " + w->pracownik().toHtmlEscaped()));

    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
        QString status = "do zwrotu";
        QString kolor;
        if (p.zwrocona()) {
            const bool zgubiona = sztuka && sztuka->stan() == StanSprzetu::Zgubiony;
            status = (zgubiona ? "zgubiona " : p.wymieniona() ? "wymieniona " : "zwrócona ") + p.dataZwrotu().toString("dd.MM.yyyy")
                     + (p.pracownikZwrotu().isEmpty() ? QString() : " (" + p.pracownikZwrotu() + ")");
            kolor = zgubiona ? KOLOR_BLAD : KOLOR_SZARY;
        }
        const int wiersz = m_tabela->rowCount();
        m_tabela->insertRow(wiersz);
        const QStringList komorki = {QString(), p.uid(), sztuka ? sztuka->nazwa() : "?", zl(p.cena()), status,
                                     QString(), p.zwrocona() ? zl(p.kara())
                                                : m_doZwrotu.contains(p.uid()) ? zl(koszt(p.uid()).kara) : QString("—")};
        for (int k = 0; k < LiczbaKolumn; ++k) {
            QTableWidgetItem* komorka = nullptr;
            if ((k == KolZwrot || k == KolUszkodzony) && !p.zwrocona() && w->otwarte()) {
                const bool uszkodzona = m_uszkodzone.contains(p.uid());
                komorka = poleWyboru(k == KolZwrot ? m_doZwrotu.contains(p.uid()) : uszkodzona);
                if (k == KolUszkodzony && uszkodzona) komorka->setText(zl(m_uszkodzone.value(p.uid())));
            } else {
                komorka = new QTableWidgetItem(komorki[k]);
            }
            if (k == KolCena || k == KolKara) komorka->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (!kolor.isEmpty()) komorka->setForeground(QColor(kolor));
            if (!p.uwagi().isEmpty()) komorka->setToolTip(p.uwagi());
            m_tabela->setItem(wiersz, k, komorka);
        }
        if (!p.zwrocona() && m_doZwrotu.contains(p.uid())) {
            for (int k = 0; k < LiczbaKolumn; ++k) m_tabela->item(wiersz, k)->setBackground(QColor(9, 105, 218, 45));
        }
    }
    m_tabela->blockSignals(false);

    const int ile = zaznaczone().size();
    const bool otwarte = w->otwarte();
    m_calosc->setEnabled(otwarte && w->liczbaNiezwroconych() > 0);
    if (otwarte && (ile > 0 || w->liczbaNiezwroconych() < int(w->pozycje().size()))) {
        QStringList brakuje;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
            if (!p.zwrocona() && !m_doZwrotu.contains(p.uid())) brakuje << (sztuka ? sztuka->nazwa() : p.uid());
        }
        m_brakuje->setText("Brakuje jeszcze: " + brakuje.join(", "));
        m_brakuje->setVisible(!brakuje.isEmpty());
    }
    m_wszystkie->setEnabled(otwarte && w->liczbaNiezwroconych() > 0);
    m_wszystkie->setText(otwarte && ile == w->liczbaNiezwroconych() && ile > 0 ? "Odznacz wszystkie"
                                                                              : "Zaznacz wszystkie");
    m_zwroc->setText(ile > 0 ? QString("Zwróć zaznaczone (%1)").arg(ile) : QString("Zwróć zaznaczone"));
    m_zwroc->setEnabled(otwarte && ile > 0);
    m_zgubiony->setEnabled(otwarte && ile > 0);
    m_wymien->setEnabled(otwarte && ile == 1);
    m_przedluz->setEnabled(otwarte);
    m_dokument->setEnabled(true);
    m_dokument->setText(otwarte ? "Umowa (PDF)" : "Rozliczenie (PDF)");

    // Zapowiedź rozliczenia – klient słyszy kwotę, zanim zwrot się zapisze
    double kary = 0.0;
    double spoznienie = 0.0;
    for (const QString& uid : zaznaczone()) {
        const Wypozyczalnia::WynikZwrotu wynik = koszt(uid);
        kary += wynik.kara;
        spoznienie += wynik.karaSpoznienie;
    }
    m_obniz->setEnabled(otwarte && (spoznienie > 0 || !m_obnizone.isEmpty()));
    if (!otwarte || ile == 0) {
        m_zapowiedz->clear();
        return;
    }
    QString tekst = QString("Po zwrocie zaznaczonych: kary <b>%1</b>").arg(zl(kary));
    if (!m_powod.isEmpty()) tekst += " (za spóźnienie obniżona: " + m_powod.toHtmlEscaped() + ")";
    if (ile == w->liczbaNiezwroconych()) {
        const double rozliczenie = w->kaucja() - w->sumaKar() - kary;
        m_platnosc->ustawKwote(-rozliczenie);
        m_platnosc->show();
        tekst += QString(" &nbsp;→&nbsp; <b style='color:%1; font-size:16px'>%2: %3</b>")
                     .arg(rozliczenie >= 0 ? KOLOR_OK : KOLOR_BLAD, rozliczenie >= 0 ? "oddasz z kaucji" : "klient dopłaci",
                          zl(qAbs(rozliczenie)));
    } else {
        tekst += ". Kaucja rozliczy się przy ostatniej sztuce.";
    }
    m_zapowiedz->setText(tekst);
}

// ------------------------------------------------------------------ akcje

void EkranZwrot::zapiszRozliczenie(const Wypozyczalnia::WynikZwrotu& ostatni)
{
    QString blad;
    if (ostatni.wszystkoZwrocone
        && !m_wypozyczalnia.dodajPlatnosc(ostatni.idWypozyczenia, -ostatni.rozliczenie, m_platnosc->forma(), "rozliczenie kaucji", &blad)) {
        QMessageBox::warning(this, "Zwrot", "Zwrot jest zapisany, ale płatność nie:\n" + blad);
    }
}

void EkranZwrot::zwrocWszystko()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (!w || !w->otwarte()) return;
    m_uszkodzone.clear();
    m_usterki.clear();
    double kary = 0.0;
    for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
        if (p.zwrocona()) continue;
        m_doZwrotu.insert(p.uid());
        kary += koszt(p.uid()).kara;
    }
    if (kary > 0) {   // klient musi najpierw usłyszeć kwotę
        odswiez();
        emit komunikat("Jest kara " + zl(kary) + " – powiedz klientowi i kliknij „Zwróć zaznaczone”", true);
        return;
    }
    zwroc();
}

void EkranZwrot::seriaZwrotow()
{
    OknoSeriiZwrotow okno(m_wypozyczalnia, this);
    if (okno.exec() == QDialog::Accepted) {
        ustawWypozyczenie(QString());
        m_wynik->setText(QString("Przyjęto serię zwrotów: <b>%1 szt.</b>").arg(okno.przyjete()));
        emit komunikat(QString("Przyjęto serię zwrotów: %1 szt.").arg(okno.przyjete()), false);
    }
    odswiez();
}

void EkranZwrot::przedluzKilka()
{
    OknoPrzedluzeniaKilku okno(m_wypozyczalnia, this);
    if (okno.exec() == QDialog::Accepted) {
        m_wynik->setText(QString("Przedłużono wypożyczeń: <b>%1</b>").arg(okno.przedluzone()));
        emit komunikat(QString("Przedłużono wypożyczeń: %1").arg(okno.przedluzone()), false);
    }
    odswiez();
}

void EkranZwrot::cofnij()
{
    const QString opis = m_wypozyczalnia.doCofniecia();
    if (!cofnijZPytaniem(this, m_wypozyczalnia)) return;
    m_wynik->setText("Cofnięto: <b>" + opis.toHtmlEscaped() + "</b>");
    emit komunikat("Cofnięto: " + opis, false);
    odswiez();
}

void EkranZwrot::zwroc()
{
    const QStringList uidy = zaznaczone();
    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, QString("zwrot %1 szt. z %2").arg(uidy.size()).arg(m_idWypozyczenia));
    QStringList linie;
    Wypozyczalnia::WynikZwrotu ostatni;
    for (const QString& uid : uidy) {
        const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid);
        if (!sztuka) continue;
        const QString nazwa = sztuka->nazwa();
        const bool uszkodzony = m_uszkodzone.contains(uid);

        Wypozyczalnia::WynikZwrotu wynik;
        QString blad;
        if (!m_wypozyczalnia.zwroc(uid, uszkodzony, &wynik, &blad, m_uszkodzone.value(uid), zaSpoznienie(uid),
                                   m_obnizone.contains(uid) ? m_powod : QString())) {
            QMessageBox::warning(this, "Zwrot", "Nie udało się przyjąć zwrotu: " + nazwa + "\n" + blad);
            emit komunikat(blad, true);
            break;   // wcześniejsze sztuki są już przyjęte
        }
        const QString usterka = m_usterki.take(uid);
        if (uszkodzony) m_wypozyczalnia.zaplecze().dodajWpis(uid, "usterka", usterka.isEmpty() ? "uszkodzony przy zwrocie, do sprawdzenia" : usterka);
        linie << liniaSztuki(nazwa, !uszkodzony ? "zwrócony"
                                    : usterka.isEmpty() ? "zwrócony uszkodzony" : "zwrócony uszkodzony: " + usterka.toHtmlEscaped(), wynik);
        ostatni = wynik;
        m_doZwrotu.remove(uid);
        m_uszkodzone.remove(uid);
    }
    if (!linie.isEmpty()) {
        pokazWynik(linie, ostatni, m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia));
        zapiszRozliczenie(ostatni);
        emit komunikat(QString("Przyjęto zwrot: %1 szt.").arg(linie.size()), false);
    }
    odswiez();
}

void EkranZwrot::zglosZgubienie()
{
    const QStringList uidy = zaznaczone();
    if (uidy.isEmpty()) return;
    QStringList nazwy;
    QMap<QString, double> zCennika;
    double suma = 0.0;
    for (const QString& uid : uidy) {
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(uid);
        if (!s) continue;
        nazwy << s->nazwa();
        zCennika[uid] = m_wypozyczalnia.kosztZwrotu(uid, StanSprzetu::Zgubiony).karaUszkodzenie;
        suma += zCennika[uid];
    }
    OknoObnizki okno("Zgubienie", "Zgłosić zgubienie:\n" + nazwy.join("\n")
                                      + "\n\nGdy sprzęt był wart mniej niż kwota z cennika, wpisz jego wartość.", suma, suma, this);
    if (okno.exec() != QDialog::Accepted) return;
    const QMap<QString, double> oplaty = OknoObnizki::podziel(zCennika, okno.kwota());
    const auto powod = [&](const QString& uid) {
        QStringList powody{okno.powod()};
        if (m_obnizone.contains(uid)) powody << m_powod;
        powody.removeAll(QString());
        return powody.join(", ");
    };

    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, "zgubienie z " + m_idWypozyczenia);
    QStringList linie;
    Wypozyczalnia::WynikZwrotu ostatni;
    for (const QString& uid : uidy) {
        const QString nazwa = m_wypozyczalnia.znajdzSprzet(uid)->nazwa();
        Wypozyczalnia::WynikZwrotu wynik;
        QString blad;
        if (!m_wypozyczalnia.zglosZgubienie(uid, &wynik, &blad, oplaty.value(uid), zaSpoznienie(uid), powod(uid))) {
            QMessageBox::warning(this, "Zgubienie", "Nie udało się zgłosić zgubienia: " + nazwa + "\n" + blad);
            emit komunikat(blad, true);
            break;
        }
        linie << liniaSztuki(nazwa, "zgubiony", wynik);
        ostatni = wynik;
        m_doZwrotu.remove(uid);
        m_uszkodzone.remove(uid);
    }
    if (!linie.isEmpty()) {
        pokazWynik(linie, ostatni, m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia));
        zapiszRozliczenie(ostatni);
        emit komunikat(QString("Zgłoszono zgubienie: %1 szt.").arg(linie.size()), false);
    }
    odswiez();
}

void EkranZwrot::obnizKare()
{
    QMap<QString, double> zCennika;
    double suma = 0.0;
    double teraz = 0.0;
    for (const QString& uid : zaznaczone()) {
        const double kara = m_wypozyczalnia.kosztZwrotu(uid, StanSprzetu::Dostepny).karaSpoznienie;
        zCennika[uid] = kara;
        suma += kara;
        teraz += m_obnizone.value(uid, 0.0);
    }
    if (suma <= 0) return;
    OknoObnizki okno("Kara za spóźnienie", "Gdy spóźnienie nie było z winy klienta, kary nie płaci albo płaci mniej.", suma, teraz, this);
    if (okno.exec() != QDialog::Accepted) return;
    m_powod = okno.powod();
    m_obnizone = m_powod.isEmpty() ? QMap<QString, double>() : OknoObnizki::podziel(zCennika, okno.kwota());
    odswiez();
}

void EkranZwrot::wymien()
{
    const QStringList uidy = zaznaczone();
    if (uidy.size() != 1) return;
    const QString stary = uidy.first();
    OknoWymiany okno(m_wypozyczalnia, stary, this);
    if (okno.exec() != QDialog::Accepted) return;
    const QString nowy = okno.uidNowej();
    QString blad;
    if (!m_wypozyczalnia.wymien(stary, nowy, okno.niesprawna(), &blad)) {
        QMessageBox::warning(this, "Wymiana", "Nie udało się wymienić sprzętu:\n" + blad);
        emit komunikat(blad, true);
        return;
    }
    if (okno.niesprawna()) m_wypozyczalnia.zaplecze().dodajWpis(stary, "usterka", "niesprawny, wymieniony klientowi na inny");
    m_doZwrotu.remove(stary);
    m_uszkodzone.remove(stary);
    m_obnizone.remove(stary);
    m_wynik->setText(QString("Wymieniono: <b>%1</b> → <b>%2</b>. Cena i kaucja bez zmian.")
                         .arg(m_wypozyczalnia.znajdzSprzet(stary)->nazwa().toHtmlEscaped(),
                              m_wypozyczalnia.znajdzSprzet(nowy)->nazwa().toHtmlEscaped()));
    emit komunikat("Wymieniono sprzęt w " + m_idWypozyczenia, false);
    odswiez();
}

void EkranZwrot::pokazDokument()
{
    QString blad;
    if (!Dokument::pokaz(m_wypozyczalnia, m_idWypozyczenia, &blad)) QMessageBox::warning(this, "Dokument", blad);
}

void EkranZwrot::przedluz()
{
    const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    if (!w) return;
    const bool naGodziny = w->godziny() > 0;
    const int najwiecej = naGodziny ? Wypozyczalnia::MAKS_GODZIN - w->godziny() : 60;
    if (najwiecej < 1) {
        QMessageBox::information(this, "Przedłużenie",
                                 QString("Na godziny można wypożyczyć najwyżej na %1 godz.").arg(Wypozyczalnia::MAKS_GODZIN));
        return;
    }
    OknoPrzedluzenia okno(m_wypozyczalnia, m_idWypozyczenia, najwiecej, this);
    if (okno.exec() != QDialog::Accepted) return;
    const int ile = okno.ile();

    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, "przedłużenie " + m_idWypozyczenia);
    double doplata = 0.0;
    QString blad;
    if (!m_wypozyczalnia.przedluz(m_idWypozyczenia, ile, &doplata, &blad)) {
        QMessageBox::warning(this, "Przedłużenie", "Nie udało się przedłużyć:\n" + blad);
        emit komunikat(blad, true);
        return;
    }
    if (!m_wypozyczalnia.dodajPlatnosc(m_idWypozyczenia, doplata, okno.forma(), "przedłużenie", &blad)) {
        QMessageBox::warning(this, "Przedłużenie", "Przedłużenie jest zapisane, ale płatność nie:\n" + blad);
    }
    w = m_wypozyczalnia.znajdzWypozyczenie(m_idWypozyczenia);
    m_wynik->setText(QString("Przedłużono <b>%1</b> o %2 %3 – nowy termin: <b>%4</b>. "
                             "<b style='color:%5'>Dopłata klienta: %6</b>")
                         .arg(w->id())
                         .arg(ile)
                         .arg(naGodziny ? "godz." : "dni", w->opisTerminu(), KOLOR_UWAGA, zl(doplata)));
    emit komunikat("Przedłużono " + w->id(), false);
    odswiez();
}

QString EkranZwrot::liniaSztuki(const QString& nazwa, const QString& rodzaj, const Wypozyczalnia::WynikZwrotu& wynik)
{
    QStringList kary;
    if (wynik.dniSpoznienia > 0) {
        kary << QString("spóźnienie %1 dni %2").arg(wynik.dniSpoznienia).arg(zl(wynik.karaSpoznienie));
    }
    if (wynik.godzinySpoznienia > 0) {
        kary << QString("po terminie %1 godz. %2").arg(wynik.godzinySpoznienia).arg(zl(wynik.karaSpoznienie));
    }
    if (wynik.doplataOddzial > 0) {
        kary << "zwrot w innym oddziale " + zl(wynik.doplataOddzial);
    }
    if (wynik.karaUszkodzenie > 0) {
        kary << (rodzaj == "zgubiony" ? "zgubienie " : "uszkodzenie ") + zl(wynik.karaUszkodzenie);
    }
    QString linia = QString("<b>%1</b> – %2, kara <b>%3</b>").arg(nazwa.toHtmlEscaped(), rodzaj, zl(wynik.kara));
    if (!kary.isEmpty()) linia += " (" + kary.join(", ") + ")";
    return linia;
}

void EkranZwrot::pokazWynik(const QStringList& linieSztuk, const Wypozyczalnia::WynikZwrotu& ostatni,
                            const Wypozyczenie* w)
{
    QStringList linie = linieSztuk;
    if (ostatni.wszystkoZwrocone && w) {
        QString koniec = QString("<br>Wypożyczenie <b>%1</b> zamknięte. Kaucja %2, kary razem %3 → ")
                             .arg(w->id(), zl(w->kaucja()), zl(w->sumaKar()));
        if (ostatni.rozliczenie >= 0) {
            koniec += QString("<b style='color:%1; font-size:16px'>zwrot dla klienta: %2</b>").arg(KOLOR_OK, zl(ostatni.rozliczenie));
        } else {
            koniec += QString("<b style='color:%1; font-size:16px'>dopłata klienta: %2</b>").arg(KOLOR_BLAD, zl(-ostatni.rozliczenie));
        }
        linie << koniec;
    } else if (w) {
        linie << QString("<span style='color:%1'>Do zwrotu zostało: %2 szt.</span>")
                     .arg(KOLOR_SZARY).arg(w->liczbaNiezwroconych());
    }
    m_wynik->setText(linie.join("<br>"));
}

void EkranZwrot::showEvent(QShowEvent* zdarzenie)
{
    QWidget::showEvent(zdarzenie);
    odswiez();
}
