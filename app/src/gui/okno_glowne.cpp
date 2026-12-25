#include "gui/okno_glowne.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "czytnik/czytnik_klawiatura.h"
#include "czytnik/czytnik_serial.h"
#include "gui/odbiorca_skanu.h"
#include "gui/wyglad.h"
#include "logika/zegar.h"

namespace {

const char* KOLOR_OK = "#1a7f37";
const char* KOLOR_BLAD = "#cf222e";
const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#6e7781";

QString tytulEkranu(OknoGlowne::Ekran ekran)
{
    switch (ekran) {
    case OknoGlowne::Ekran::Dzis: return "Dziś";
    case OknoGlowne::Ekran::Wypozyczenie: return "Wypożyczenie";
    case OknoGlowne::Ekran::Rezerwacje: return "Rezerwacje";
    case OknoGlowne::Ekran::Zwrot: return "Zwrot";
    case OknoGlowne::Ekran::Sprzet: return "Sprzęt";
    case OknoGlowne::Ekran::Klienci: return "Klienci";
    case OknoGlowne::Ekran::Przeterminowane: return "Przeterminowane";
    case OknoGlowne::Ekran::Oddzialy: return "Inne oddziały";
    case OknoGlowne::Ekran::Raporty: return "Raporty";
    }
    return {};
}

// Zaślepka ekranu, dopóki nie ma gotowego widoku
QWidget* zaslepka(const QString& tytul, const QString& autor)
{
    auto* etykieta = new QLabel(QString("<h2>%1</h2><p style='color:%2'>Ekran w przygotowaniu (%3)</p>")
                                    .arg(tytul, KOLOR_SZARY, autor));
    etykieta->setAlignment(Qt::AlignCenter);
    return etykieta;
}

}  // namespace

OknoGlowne::OknoGlowne(const QString& oddzial, const QString& portCzytnika, Zegar& zegar, QWidget* rodzic)
    : QMainWindow(rodzic), m_zegar(zegar), m_oddzial(oddzial)
{
    setWindowTitle("Sieć wypożyczalni sprzętu zimowego" + (oddzial.isEmpty() ? "" : " – " + oddzial));
    resize(1100, 700);

    m_czytnikNfc = new CzytnikSerial(portCzytnika, this);
    m_wpisywanieUid = new CzytnikKlawiatura(this);

    // Oba czytniki obsługiwane tak samo – przez klasę bazową Czytnik
    for (Czytnik* czytnik : {static_cast<Czytnik*>(m_czytnikNfc), static_cast<Czytnik*>(m_wpisywanieUid)}) {
        connect(czytnik, &Czytnik::tagOdczytany, this, &OknoGlowne::obsluzTag);
    }
    connect(m_czytnikNfc, &Czytnik::stanZmieniony, this, &OknoGlowne::odswiezStanCzytnika);

    zbudujMenu();
    zbudujZakladki();

    auto* srodek = new QWidget;
    auto* uklad = new QVBoxLayout(srodek);
    uklad->setContentsMargins(8, 8, 8, 4);
    uklad->addWidget(m_zakladki, 1);
    m_blad = new QLabel;
    m_blad->setWordWrap(true);
    m_blad->setTextFormat(Qt::PlainText);
    m_blad->setStyleSheet(QString("background: %1; color: white; font-size: 16px; font-weight: bold;"
                                  " border-radius: 4px; padding: 10px 14px;").arg(KOLOR_BLAD));
    m_blad->hide();
    m_koniecBledu = new QTimer(this);
    m_koniecBledu->setSingleShot(true);
    connect(m_koniecBledu, &QTimer::timeout, m_blad, &QWidget::hide);
    uklad->addWidget(m_blad);
    uklad->addWidget(zbudujPanelCzytnika());
    setCentralWidget(srodek);

    zbudujPasekStanu();

    connect(&m_zegar, &Zegar::zmieniono, this, &OknoGlowne::odswiezDate);
    connect(&m_zegar, &Zegar::tyknelo, this, &OknoGlowne::odswiezDate);
    ustawTrybDebug(false);
    odswiezStanCzytnika(m_czytnikNfc->stan(), m_czytnikNfc->opisStanu());

    // Czytnik NFC działa zawsze; start po pokazaniu okna (otwarcie portu restartuje ESP)
    QTimer::singleShot(0, this, [this] { m_czytnikNfc->uruchom(); });
}

// ------------------------------------------------------------------ budowa okna

void OknoGlowne::zbudujMenu()
{
    // Menu zawsze w oknie (na macOS Qt domyślnie przenosi je do górnego paska systemu) –
    // tak samo na każdym systemie i widoczne na zrzutach okna
    menuBar()->setNativeMenuBar(false);

    QMenu* plik = menuBar()->addMenu("&Plik");
    plik->addAction("Zmień &pracownika…", this, &OknoGlowne::zmianaPracownika);
    plik->addAction("Zmień swój P&IN…", this, &OknoGlowne::zmianaPinu);
    plik->addAction("Za&blokuj", QKeySequence("Ctrl+L"), this, &OknoGlowne::blokowanie);
    plik->addSeparator();
    plik->addAction("&Przywróć dane z kopii…", this, &OknoGlowne::przywracanieKopii);
    plik->addAction("Folder z kopiami &danych", this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir("dane/kopie").absolutePath()));
    });
    plik->addSeparator();
    plik->addAction("&Zakończ", QKeySequence::Quit, this, &QWidget::close);

    QMenu* ustawienia = menuBar()->addMenu("&Ustawienia");
    ustawienia->addAction("&Cennik i godziny otwarcia…", this, &OknoGlowne::zmianaCennika);
    ustawienia->addAction("&Pracownicy…", this, &OknoGlowne::listaPracownikow);
    ustawienia->addAction("Kod &zapasowy do danych…", this, &OknoGlowne::kodZapasowy);
    zbudujMenuWygladu(ustawienia);
    ustawienia->addSeparator();
    m_akcjaDebug = ustawienia->addAction("Tryb debugowania…", this, &OknoGlowne::przelaczTrybDebug);
    m_akcjaDebug->setCheckable(true);

    auto* czas = new QMenu("&Symulacja czasu", this);
    czas->addAction("Przesuń o 1 dzień", QKeySequence("Ctrl+]"), this, [this] { m_zegar.przesun(1); });
    czas->addAction("Przesuń o 7 dni", this, [this] { m_zegar.przesun(7); });
    czas->addAction("Przesuń o…", this, &OknoGlowne::przesunZegarOWybrane);
    czas->addSeparator();
    czas->addAction("Przywróć dzisiejszą datę", QKeySequence("Ctrl+0"), this, [this] { m_zegar.resetuj(); });
    dodajMenuDebug(czas);
}

void OknoGlowne::zbudujMenuWygladu(QMenu* ustawienia)
{
    QMenu* litery = ustawienia->addMenu("&Wielkość liter");
    auto* grupaLiter = new QActionGroup(this);
    for (const auto& [nazwa, procent] : {std::pair("Zwykłe", 100), std::pair("Większe", 120), std::pair("Największe", 140)}) {
        QAction* akcja = litery->addAction(nazwa, this, [procent = procent] { Wyglad::ustawPowiekszenie(procent); });
        akcja->setCheckable(true);
        akcja->setChecked(Wyglad::powiekszenie() == procent);
        grupaLiter->addAction(akcja);
    }
    QMenu* motyw = ustawienia->addMenu("&Motyw");
    auto* grupaMotywu = new QActionGroup(this);
    for (const auto& [nazwa, ktory] : {std::pair("Jak w systemie", Wyglad::Motyw::Systemowy), std::pair("Jasny", Wyglad::Motyw::Jasny),
                                       std::pair("Ciemny", Wyglad::Motyw::Ciemny)}) {
        QAction* akcja = motyw->addAction(nazwa, this, [ktory = ktory] { Wyglad::ustawMotyw(ktory); });
        akcja->setCheckable(true);
        akcja->setChecked(Wyglad::motyw() == ktory);
        grupaMotywu->addAction(akcja);
    }
    ustawienia->addAction("Domyślne szerokości &kolumn", this, [this] {
        Wyglad::zapomnijKolumny();
        pokazKomunikat("Szerokości kolumn dopasują się przy następnym otwarciu zakładki");
    });
}

void OknoGlowne::dodajMenuDebug(QMenu* menu)
{
    menuBar()->addMenu(menu);
    menu->menuAction()->setVisible(m_debug);
    m_menuDebug.append(menu);
}

void OknoGlowne::zbudujZakladki()
{
    m_zakladki = new QTabWidget;
    m_zakladki->setDocumentMode(true);

    const std::pair<Ekran, const char*> ekrany[] = {
        {Ekran::Dzis, "Mati"},
        {Ekran::Wypozyczenie, "Jan"},
        {Ekran::Rezerwacje, "Mati"},
        {Ekran::Zwrot, "Jan"},
        {Ekran::Sprzet, "Mati"},
        {Ekran::Klienci, "Mati"},
        {Ekran::Przeterminowane, "Mati"},
        {Ekran::Oddzialy, "Jan"},
        {Ekran::Raporty, "Mati"},
    };
    for (const auto& [ekran, autor] : ekrany) {
        m_zakladki->addTab(zaslepka(tytulEkranu(ekran), autor), tytulEkranu(ekran));
    }

    connect(m_zakladki, &QTabWidget::currentChanged, this, [this](int indeks) {
        emit ekranZmieniony(static_cast<Ekran>(indeks));
    });
}

QWidget* OknoGlowne::zbudujPanelCzytnika()
{
    m_panelCzytnika = new QFrame;
    m_panelCzytnika->setObjectName("panelCzytnika");
    auto* uklad = new QHBoxLayout(m_panelCzytnika);
    uklad->setContentsMargins(12, 8, 12, 8);

    m_stanCzytnika = new QLabel;
    m_stanCzytnika->setTextFormat(Qt::RichText);
    m_stanCzytnika->setWordWrap(true);
    uklad->addWidget(m_stanCzytnika, 1);

    m_polaczPonownie = new QPushButton("Połącz ponownie");
    uklad->addWidget(m_polaczPonownie);

    // Tylko w trybie debugowania: udawany skan – UID wpisany ręcznie
    m_debugUid = new QWidget;
    auto* ukladUid = new QHBoxLayout(m_debugUid);
    ukladUid->setContentsMargins(16, 0, 0, 0);
    ukladUid->addWidget(new QLabel("Wpisz UID (debug):"));
    m_poleUid = new QLineEdit;
    m_poleUid->setPlaceholderText("np. 6CB3DC42");
    m_poleUid->setMinimumWidth(110);
    m_poleUid->setMaximumWidth(180);
    ukladUid->addWidget(m_poleUid);
    auto* skanuj = new QPushButton("Skanuj");
    ukladUid->addWidget(skanuj);
    uklad->addWidget(m_debugUid);

    uklad->addSpacing(16);
    uklad->addWidget(new QLabel("Ostatni tag:"));
    m_ostatniTag = new QLabel("—");
    m_ostatniTag->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont czcionkaUid = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    czcionkaUid.setBold(true);
    m_ostatniTag->setFont(czcionkaUid);
    m_ostatniTag->setMinimumWidth(110);
    uklad->addWidget(m_ostatniTag);

    connect(m_polaczPonownie, &QPushButton::clicked, m_czytnikNfc, &CzytnikSerial::polaczPonownie);
    connect(m_poleUid, &QLineEdit::returnPressed, this, &OknoGlowne::wprowadzUidRecznie);
    connect(skanuj, &QPushButton::clicked, this, &OknoGlowne::wprowadzUidRecznie);

    return m_panelCzytnika;
}

void OknoGlowne::zbudujPasekStanu()
{
    m_komunikat = new QLabel;
    m_znacznikDebug = new QLabel(" DEBUG ");
    m_znacznikDebug->setStyleSheet(
        QString("background: %1; color: white; font-weight: bold; border-radius: 3px;").arg(KOLOR_BLAD));
    m_stanPracownika = new QLabel("Pracownik: —");
    m_stanOddzialu = new QLabel(m_oddzial.isEmpty() ? "Oddział: brak w config.txt" : "Oddział: " + m_oddzial);
    m_stanSerwera = new QLabel;
    m_stanSerwera->hide();   // pokazuje się po ustawStanSerwera()
    m_stanDaty = new QLabel;

    statusBar()->addWidget(m_komunikat, 1);
    statusBar()->addPermanentWidget(m_znacznikDebug);
    statusBar()->addPermanentWidget(m_stanPracownika);
    statusBar()->addPermanentWidget(m_stanOddzialu);
    statusBar()->addPermanentWidget(m_stanSerwera);
    statusBar()->addPermanentWidget(m_stanDaty);
}

// ------------------------------------------------------------------ ekrany i komunikaty

void OknoGlowne::ustawEkran(Ekran ekran, QWidget* widok)
{
    const int indeks = static_cast<int>(ekran);
    const bool aktualny = m_zakladki->currentIndex() == indeks;
    QWidget* stary = m_zakladki->widget(indeks);
    m_zakladki->removeTab(indeks);
    m_zakladki->insertTab(indeks, widok, tytulEkranu(ekran));
    delete stary;
    if (aktualny) m_zakladki->setCurrentIndex(indeks);
}

OknoGlowne::Ekran OknoGlowne::aktualnyEkran() const
{
    return static_cast<Ekran>(m_zakladki->currentIndex());
}

void OknoGlowne::przejdzDo(Ekran ekran)
{
    m_zakladki->setCurrentIndex(static_cast<int>(ekran));
}

void OknoGlowne::ustawLicznik(Ekran ekran, int ile)
{
    m_zakladki->setTabText(static_cast<int>(ekran), tytulEkranu(ekran) + (ile > 0 ? QString(" (%1)").arg(ile) : QString()));
}

void OknoGlowne::pokazKomunikat(const QString& tekst, bool blad)
{
    m_komunikat->setText(QTime::currentTime().toString("HH:mm:ss") + "  " + tekst);
    m_komunikat->setStyleSheet(blad ? QString("color: %1;").arg(KOLOR_BLAD) : QString());
    m_komunikat->setToolTip(tekst);
    m_blad->setVisible(blad);
    if (blad) {
        m_blad->setText(tekst);
        m_koniecBledu->start(CZAS_BLEDU_MS);
        QApplication::beep();
    }
}

void OknoGlowne::ustawPracownika(const QString& nazwa)
{
    m_stanPracownika->setText("Pracownik: " + nazwa);
}

void OknoGlowne::ustawStanSerwera(const QString& tekst, bool problem, const QString& szczegoly)
{
    m_stanSerwera->setText(tekst);
    m_stanSerwera->setStyleSheet(problem ? QString("color: %1;").arg(KOLOR_UWAGA) : QString());
    m_stanSerwera->setToolTip(szczegoly);
    m_stanSerwera->show();
}

// ------------------------------------------------------------------ tryb debugowania

bool OknoGlowne::trybDebug() const
{
    return m_debug;
}

void OknoGlowne::ustawTrybDebug(bool wlaczony)
{
    const bool zmiana = wlaczony != m_debug;
    m_debug = wlaczony;

    m_akcjaDebug->setChecked(wlaczony);
    for (QMenu* menu : std::as_const(m_menuDebug)) menu->menuAction()->setVisible(wlaczony);
    m_debugUid->setVisible(wlaczony);
    m_znacznikDebug->setVisible(wlaczony);

    if (wlaczony) {
        m_wpisywanieUid->uruchom();
    } else {
        m_wpisywanieUid->zatrzymaj();
        m_zegar.resetuj();   // poza debugiem zawsze prawdziwa data
    }
    odswiezDate();

    if (zmiana) {
        pokazKomunikat(wlaczony ? "Włączono tryb debugowania" : "Wyłączono tryb debugowania – prawdziwa data");
        emit trybDebugZmieniony(wlaczony);
    }
}

void OknoGlowne::przelaczTrybDebug()
{
    if (m_debug) {
        ustawTrybDebug(false);
        return;
    }

    m_akcjaDebug->setChecked(false);   // zaznaczy się dopiero po poprawnym kodzie
    bool ok = false;
    const QString kod = QInputDialog::getText(this, "Tryb debugowania", "Kod:", QLineEdit::Password, {}, &ok);
    if (!ok) {
        return;
    }
    if (kod == KOD_DEBUG) {
        ustawTrybDebug(true);
    } else {
        pokazKomunikat("Błędny kod trybu debugowania", true);
    }
}

// ------------------------------------------------------------------ czytnik

void OknoGlowne::wprowadzUidRecznie()
{
    QString blad;
    if (m_wpisywanieUid->wprowadz(m_poleUid->text(), &blad)) {
        m_poleUid->clear();
    } else {
        pokazKomunikat(blad, true);
        m_poleUid->selectAll();
    }
}

void OknoGlowne::obsluzTag(const QString& uid)
{
    m_ostatniTag->setText(uid);
    emit skan();
    if (QWidget* okienko = QApplication::activeModalWidget()) {
        auto* odbiorca = dynamic_cast<OdbiorcaSkanu*>(okienko);
        if (odbiorca && odbiorca->przyjmijSkan(uid)) {
            pokazKomunikat("Zeskanowano " + uid);
        } else {
            pokazKomunikat("Skan pominięty: " + uid + ". Najpierw zamknij otwarte okienko", true);
        }
        return;
    }
    pokazKomunikat("Zeskanowano " + uid);
    emit tagZeskanowany(uid);
}

void OknoGlowne::odswiezStanCzytnika(Czytnik::Stan stan, const QString& opis)
{
    QString kolor = KOLOR_SZARY;
    QString tlo;
    switch (stan) {
    case Czytnik::Stan::Gotowy:
        kolor = KOLOR_OK;
        break;
    case Czytnik::Stan::Laczenie:
        kolor = KOLOR_UWAGA;
        break;
    case Czytnik::Stan::Brak:
    case Czytnik::Stan::Problem:
        kolor = KOLOR_BLAD;
        tlo = "background: rgba(207, 34, 46, 30);";   // półprzezroczyste – czytelne też w ciemnym motywie
        break;
    case Czytnik::Stan::Zatrzymany:
        break;
    }

    m_stanCzytnika->setText(QString("<span style='color:%1; font-size:18px'>●</span>&nbsp; "
                                    "<b>Czytnik NFC:</b> <span style='color:%1'>%2</span>")
                                .arg(kolor, opis.toHtmlEscaped()));
    m_panelCzytnika->setStyleSheet(QString("QFrame#panelCzytnika { border: 1px solid %1; border-radius: 4px; %2 }")
                                       .arg(stan == Czytnik::Stan::Gotowy ? "#d0d7de" : kolor, tlo));

    if (stan == Czytnik::Stan::Problem) {
        pokazKomunikat("Problem z czytnikiem NFC: " + opis, true);
    }
}

// ------------------------------------------------------------------ symulacja czasu

void OknoGlowne::odswiezDate()
{
    QString tekst = "Data: " + m_zegar.dzis().toString("dd.MM.yyyy");
    if (m_zegar.tempo() != 1) {
        tekst = QString("<span style='color:%1; font-weight:bold'>%2 (%3)</span>")
                    .arg(KOLOR_UWAGA, tekst + m_zegar.teraz().toString(" HH:mm"),
                         m_zegar.tempo() ? QString("symulacja, %1× szybciej").arg(m_zegar.tempo()) : QString("symulacja wstrzymana"));
    } else if (m_zegar.symulacja()) {
        tekst = QString("<span style='color:%1; font-weight:bold'>%2 (symulacja %3%4 dni)</span>")
                    .arg(KOLOR_UWAGA, tekst, m_zegar.przesuniecie() > 0 ? "+" : "")
                    .arg(m_zegar.przesuniecie());
    }
    m_stanDaty->setText(tekst);
}

void OknoGlowne::przesunZegarOWybrane()
{
    bool ok = false;
    const int dni = QInputDialog::getInt(this, "Symulacja czasu",
                                         "Przesuń datę o tyle dni (ujemne = wstecz):",
                                         1, -365, 365, 1, &ok);
    if (ok) m_zegar.przesun(dni);
}
