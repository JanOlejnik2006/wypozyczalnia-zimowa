#include "gui/okno_cennika.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimeEdit>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

namespace {

const QStringList SKROTY{"pn", "wt", "sr", "cz", "pt", "sb", "nd"};   // jak w oddzialy.txt
const QStringList NAZWY{"Poniedziałek", "Wtorek", "Środa", "Czwartek", "Piątek", "Sobota", "Niedziela"};

enum Zakladka { Stawki, Komplety, Naprawy, Zasady, Godziny };

QString tekst(double kwota, bool pustaGdyZero = false)
{
    return pustaGdyZero && kwota <= 0 ? QString() : QString::number(kwota, 'f', 2);
}

QString komorka(const QTableWidget* tabela, int wiersz, int kolumna)
{
    const QTableWidgetItem* pole = tabela->item(wiersz, kolumna);
    return pole ? pole->text().replace(';', ' ').simplified() : QString();
}

bool kwota(QString zapis, double& wynik)
{
    bool ok = false;
    wynik = zapis.replace(',', '.').remove(' ').toDouble(&ok);
    return ok && wynik >= 0 && wynik < 1e6;
}

QTableWidget* doEdycji(const QStringList& naglowki, int rozciagana)
{
    QTableWidget* tabela = nowaTabela(naglowki, rozciagana);
    tabela->setEditTriggers(QAbstractItemView::AllEditTriggers);
    tabela->setSelectionBehavior(QAbstractItemView::SelectItems);
    return tabela;
}

}  // namespace

OknoCennika::OknoCennika(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Cennik i godziny otwarcia");
    resize(940, 460);
    m_zakladki = new QTabWidget;
    m_zakladki->addTab(zakladkaStawek(), "Stawki");   // kolejność jak w Zakladka
    m_zakladki->addTab(zakladkaKompletow(), "Komplety");
    m_zakladki->addTab(zakladkaNapraw(), "Drobne naprawy");
    m_zakladki->addTab(zakladkaZasad(), "Zasady");
    m_zakladki->addTab(zakladkaGodzin(), "Godziny otwarcia");
    auto* uwaga = new QLabel("Zmiany działają od razu, także przy przedłużaniu i zwrocie sprzętu, który jest już u klientów, oraz na stronie WWW.");
    uwaga->setWordWrap(true);
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zapisz", QDialogButtonBox::AcceptRole)->setAutoDefault(false);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole)->setAutoDefault(false);
    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_zakladki, 1);
    uklad->addWidget(uwaga);
    uklad->addWidget(przyciski);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoCennika::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

// ------------------------------------------------------------------ zakładki

QWidget* OknoCennika::zakladkaStawek()
{
    m_stawki = doEdycji({"Sprzęt", "Dzień", "Kaucja", "Dzień spóźnienia", "Uszkodzenie", "Zgubienie", "Godzina", "Dzień weekendu", "Tydzień"}, 0);
    const Cennik& cennik = m_wypozyczalnia.cennik();
    for (const QString& typ : cennik.typy()) {
        const Cennik::Stawka s = cennik.stawka(typ);
        dodajWiersz(m_stawki, {typ, tekst(s.cenaDzien), tekst(s.kaucja), tekst(s.karaDzien), tekst(s.karaUszkodzenie), tekst(s.karaZgubienie),
                               tekst(s.cenaGodzina, true), tekst(s.cenaWeekend, true), tekst(s.cenaTydzien, true)});
        QTableWidgetItem* nazwa = m_stawki->item(m_stawki->rowCount() - 1, 0);
        nazwa->setFlags(nazwa->flags() & ~Qt::ItemIsEditable);
    }
    auto* zakladka = new QWidget;
    auto* uklad = new QVBoxLayout(zakladka);
    uklad->addWidget(m_stawki, 1);
    uklad->addWidget(new QLabel("Kwoty w zł. Puste pole w trzech ostatnich kolumnach = nie ma takiej taryfy."));
    return zakladka;
}

QWidget* OknoCennika::zPrzyciskami(QTableWidget* tabela)
{
    auto* zakladka = new QWidget;
    auto* dodaj = new QPushButton("Dodaj wiersz");
    auto* usun = new QPushButton("Usuń wiersz");
    auto* przyciski = new QHBoxLayout;
    przyciski->addWidget(dodaj);
    przyciski->addWidget(usun);
    przyciski->addStretch();
    auto* uklad = new QVBoxLayout(zakladka);
    uklad->addWidget(tabela, 1);
    uklad->addLayout(przyciski);
    for (QPushButton* p : {dodaj, usun}) p->setAutoDefault(false);
    connect(dodaj, &QPushButton::clicked, this, [tabela] {
        dodajWiersz(tabela, QStringList(tabela->columnCount(), QString()));
        tabela->setCurrentCell(tabela->rowCount() - 1, 0);
        tabela->editItem(tabela->currentItem());
    });
    connect(usun, &QPushButton::clicked, this, [tabela] {
        if (tabela->currentRow() >= 0) tabela->removeRow(tabela->currentRow());
    });
    return zakladka;
}

QWidget* OknoCennika::zakladkaKompletow()
{
    m_komplety = doEdycji({"Nazwa", "Rodzaje sprzętu, połączone znakiem +", "Rabat [%]"}, 0);
    for (const Cennik::Komplet& k : m_wypozyczalnia.cennik().komplety()) {
        dodajWiersz(m_komplety, {k.nazwa, k.typy.join('+'), QString::number(k.rabatProcent)});
    }
    return zPrzyciskami(m_komplety);
}

QWidget* OknoCennika::zakladkaNapraw()
{
    m_naprawy = doEdycji({"Rodzaj sprzętu", "Naprawa", "Kwota [zł]"}, 1);
    for (const Cennik::Naprawa& n : m_wypozyczalnia.cennik().naprawy()) dodajWiersz(m_naprawy, {n.typ, n.nazwa, tekst(n.kwota)});
    return zPrzyciskami(m_naprawy);
}

QWidget* OknoCennika::zakladkaZasad()
{
    const Cennik::Zasady& z = m_wypozyczalnia.cennik().zasady();
    const Cennik::Oplaty& o = m_wypozyczalnia.cennik().oplaty();
    const auto calkowita = [](int wartosc, const QString& przed, const QString& po) {
        auto* pole = new QSpinBox;
        pole->setRange(0, 1000);
        pole->setSpecialValueText("wyłączone");
        pole->setPrefix(przed);
        pole->setSuffix(po);
        pole->setValue(wartosc);
        return pole;
    };
    const auto ulamek = [](double wartosc, double maks, const QString& po) {
        auto* pole = new QDoubleSpinBox;
        pole->setRange(0.0, maks);
        pole->setSuffix(po);
        pole->setValue(wartosc);
        return pole;
    };
    m_stalyOd = calkowita(z.stalyKlientOd, "od ", " wypożyczeń");
    m_stalyRabat = ulamek(z.stalyKlientRabat, 99.0, " %");
    m_przegladCo = calkowita(z.przegladCo, "co ", " wypożyczeń");
    m_blokada = calkowita(z.blokadaMinut, "po ", " min bez ruchu");
    m_zwrotObcy = ulamek(o.zwrotWInnymOddziale, 10000.0, " zł za sztukę");
    m_sprowadzenie = ulamek(o.zamowienie, 10000.0, " zł za sztukę");
    auto* zakladka = new QWidget;
    auto* uklad = new QFormLayout(zakladka);
    uklad->addRow("Stały klient:", m_stalyOd);
    uklad->addRow("Rabat stałego klienta:", m_stalyRabat);
    uklad->addRow("Ostrzenie i smarowanie nart i snowboardów:", m_przegladCo);
    uklad->addRow("Blokada programu:", m_blokada);
    uklad->addRow("Zwrot w innym oddziale:", m_zwrotObcy);
    uklad->addRow("Sprowadzenie z innego oddziału:", m_sprowadzenie);
    return zakladka;
}

QWidget* OknoCennika::zakladkaGodzin()
{
    const Oddzial oddzial = m_wypozyczalnia.zaplecze().oddzial();
    m_telefon = new QLineEdit(oddzial.telefon());
    auto* zakladka = new QWidget;
    auto* uklad = new QFormLayout(zakladka);
    uklad->addRow("Telefon oddziału " + oddzial.id() + ":", m_telefon);
    for (int i = 0; i < 7; ++i) {
        const Oddzial::Godziny g = oddzial.godziny(i + 1);
        Dzien dzien{new QCheckBox("otwarte"), new QTimeEdit(g.otwarte() ? g.otwarcie : QTime(9, 0)),
                    new QTimeEdit(g.otwarte() ? g.zamkniecie : QTime(17, 0))};
        dzien.otwarte->setChecked(g.otwarte());
        auto* wiersz = new QHBoxLayout;
        wiersz->addWidget(dzien.otwarte);
        for (QTimeEdit* pole : {dzien.od, dzien.doGodziny}) {
            pole->setDisplayFormat("HH:mm");
            pole->setEnabled(g.otwarte());
            connect(dzien.otwarte, &QCheckBox::toggled, pole, &QWidget::setEnabled);
        }
        wiersz->addWidget(dzien.od);
        wiersz->addWidget(new QLabel("–"));
        wiersz->addWidget(dzien.doGodziny);
        wiersz->addStretch();
        uklad->addRow(NAZWY[i] + ":", wiersz);
        m_dni.push_back(dzien);
    }
    QStringList swieta;
    for (const QString& czesc : oddzial.zapisGodzin().split(',', Qt::SkipEmptyParts)) {
        if (czesc.trimmed()[0].isDigit()) swieta << czesc.trimmed();
    }
    m_swieta = new QLineEdit(swieta.join(", "));
    m_swieta->setPlaceholderText("24.12 8:00-14:00, 25.12 zamkniete, 28.03.2027 zamkniete");
    m_swieta->setToolTip("Dzień bez roku powtarza się co rok");
    uklad->addRow("Święta:", m_swieta);
    return zakladka;
}

// ------------------------------------------------------------------ zapis

bool OknoCennika::odczytaj(Cennik& cennik, QString& blad)
{
    const auto zle = [this, &blad](Zakladka zakladka, const QString& opis) {
        m_zakladki->setCurrentIndex(zakladka);
        blad = opis;
        return false;
    };
    for (int w = 0; w < m_stawki->rowCount(); ++w) {
        const QString typ = komorka(m_stawki, w, 0);
        double kwoty[8] = {};
        for (int k = 0; k < 8; ++k) {
            const QString zapis = komorka(m_stawki, w, k + 1);
            if (k >= 5 && zapis.isEmpty()) continue;
            if (!kwota(zapis, kwoty[k])) return zle(Stawki, typ + ": niepoprawna kwota „" + zapis + "”");
        }
        cennik.ustaw(typ, {kwoty[0], kwoty[1], kwoty[2], kwoty[3], kwoty[4], kwoty[5], kwoty[6], kwoty[7]});
    }
    // Te same warunki co przy wczytywaniu plików – inaczej program nie otworzyłby się następnym razem
    for (int w = 0; w < m_komplety->rowCount(); ++w) {
        Cennik::Komplet k{komorka(m_komplety, w, 0), {}, 0.0};
        const QStringList typy = komorka(m_komplety, w, 1).split('+', Qt::SkipEmptyParts);
        if (k.nazwa.isEmpty() && typy.isEmpty()) continue;
        for (const QString& typ : typy) k.typy << typ.trimmed().toLower();
        if (k.nazwa.isEmpty()) return zle(Komplety, "komplet bez nazwy");
        if (k.typy.size() < 2) return zle(Komplety, k.nazwa + ": komplet to co najmniej dwa rodzaje sprzętu, np. narty+buty");
        for (const QString& typ : std::as_const(k.typy)) {
            if (!cennik.zawiera(typ)) return zle(Komplety, k.nazwa + ": nie ma sprzętu „" + typ + "”. Są: " + cennik.typy().join(", "));
            if (k.typy.count(typ) > 1) return zle(Komplety, k.nazwa + ": „" + typ + "” jest dwa razy");
        }
        if (!kwota(komorka(m_komplety, w, 2), k.rabatProcent) || k.rabatProcent <= 0 || k.rabatProcent >= 100) {
            return zle(Komplety, k.nazwa + ": rabat musi być większy od 0 i mniejszy od 100%");
        }
        cennik.dodajKomplet(k);
    }
    for (int w = 0; w < m_naprawy->rowCount(); ++w) {
        Cennik::Naprawa n{komorka(m_naprawy, w, 0).toLower(), komorka(m_naprawy, w, 1), 0.0};
        if (n.typ.isEmpty() && n.nazwa.isEmpty()) continue;
        if (!cennik.zawiera(n.typ)) return zle(Naprawy, "nie ma sprzętu „" + n.typ + "”. Są: " + cennik.typy().join(", "));
        if (n.nazwa.isEmpty()) return zle(Naprawy, "naprawa bez nazwy");
        if (!kwota(komorka(m_naprawy, w, 2), n.kwota)) return zle(Naprawy, n.nazwa + ": niepoprawna kwota");
        cennik.dodajNaprawe(n);
    }
    cennik.ustawZasady({m_stalyOd->value(), m_stalyRabat->value(), m_przegladCo->value(), m_blokada->value()});
    cennik.ustawOplaty({m_zwrotObcy->value(), m_sprowadzenie->value()});
    return true;
}

bool OknoCennika::odczytajGodziny(Oddzial& oddzial, QString& blad)
{
    QStringList czesci;
    for (int i = 0; i < 7; ++i) {
        const Dzien& d = m_dni[std::size_t(i)];
        if (!d.otwarte->isChecked()) continue;
        if (d.doGodziny->time() <= d.od->time()) {
            m_zakladki->setCurrentIndex(Godziny);
            blad = NAZWY[i] + ": zamknięcie musi być po otwarciu";
            return false;
        }
        czesci << SKROTY[i] + " " + d.od->time().toString("H:mm") + "-" + d.doGodziny->time().toString("H:mm");
    }
    const QString swieta = m_swieta->text().replace(';', ',').simplified();
    if (!swieta.isEmpty()) czesci << swieta;
    Oddzial nowy(oddzial.id(), m_telefon->text().replace(';', ' ').simplified());
    if (oddzial.maPolozenie()) nowy.ustawPolozenie(oddzial.szerokosc(), oddzial.dlugosc());
    if (!nowy.ustawGodziny(czesci.join(", "))) {
        m_zakladki->setCurrentIndex(Godziny);
        blad = "święta: wpisz np. 24.12 8:00-14:00, 25.12 zamkniete";
        return false;
    }
    oddzial = nowy;
    return true;
}

void OknoCennika::zapisz()
{
    for (QTableWidget* tabela : {m_stawki, m_komplety, m_naprawy}) tabela->setCurrentCell(-1, -1);   // kończy edycję otwartego pola
    Cennik cennik;
    Oddzial oddzial = m_wypozyczalnia.zaplecze().oddzial();
    QString blad;
    if (!odczytaj(cennik, blad) || !odczytajGodziny(oddzial, blad) || !m_wypozyczalnia.zmienCennik(cennik, &blad)
        || !m_wypozyczalnia.zaplecze().zmienOddzial(oddzial, &blad)) {
        QMessageBox::warning(this, windowTitle(), "Nie zapisano: " + blad);
        return;
    }
    accept();
}
