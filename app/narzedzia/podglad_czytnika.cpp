// Podgląd czytnika NFC – narzędzie do testów i debugowania czytnika (Qt).
// Sam znajduje czytnik, łączy się z nim i pokazuje wszystko, co wysyła.
//
// Tryb testowy: podglad_czytnika --zrzut plik.png [sekundy]
// – działa normalnie z czytnikiem, po podanym czasie (domyślnie 15 s) zapisuje zrzut okna i kończy.

#include <map>

#include <QApplication>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPalette>
#include <QPushButton>
#include <QSerialPortInfo>
#include <QSplitter>
#include <QStyleFactory>
#include <QTableWidget>
#include <QTextStream>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

#include "polaczenie_czytnika.h"

QString godzina()
{
    return QTime::currentTime().toString("HH:mm:ss");
}

// Ustawienie port_czytnika z config.txt; "auto", gdy nie ma pliku albo wpisu
QString ustawieniePortu()
{
    QFile plik("config.txt");
    if (plik.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream wejscie(&plik);
        while (!wejscie.atEnd()) {
            QString linia = wejscie.readLine().trimmed();
            if (linia.startsWith("port_czytnika=")) return linia.mid(14);
        }
    }
    return "auto";
}

const char* STYL = R"(
QWidget { font-size: 13px; color: #1f2328; }
QMainWindow { background: #ffffff; }
#panel { background: #f3f5f8; border-right: 1px solid #d0d7de; }
#naglowek { font-weight: 600; color: #656d76; padding-top: 6px; }
#ostatniTag { font-family: Menlo, Consolas, monospace; font-size: 34px; font-weight: 700; color: #1a7f37; }
#czasTagu, #podpowiedz { color: #656d76; }
#status { font-size: 15px; font-weight: 600; }
QPushButton { padding: 7px 14px; border: 1px solid #d0d7de; border-radius: 6px; background: #ffffff; }
QPushButton:hover { background: #eef1f4; }
QPushButton#glowny { background: #1f6feb; color: #ffffff; border: none; font-weight: 600; }
QListWidget, QTableWidget { border: 1px solid #d0d7de; border-radius: 6px; background: #ffffff; }
QListWidget#porty::item { padding: 6px 8px; }
QListWidget#porty::item:selected { background: #ddf4ff; color: #1f2328; }
QListWidget#log { font-family: Menlo, Consolas, monospace; font-size: 12px; }
QHeaderView::section { background: #f6f8fa; padding: 6px 8px; border: none; border-bottom: 1px solid #d0d7de; font-weight: 600; }
)";

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);
    aplikacja.setStyle(QStyleFactory::create("Fusion"));
    QPalette jasna;   // jasny motyw niezależnie od trybu ciemnego systemu
    jasna.setColor(QPalette::Window, QColor("#ffffff"));
    jasna.setColor(QPalette::Base, QColor("#ffffff"));
    jasna.setColor(QPalette::AlternateBase, QColor("#f6f8fa"));
    jasna.setColor(QPalette::Text, QColor("#1f2328"));
    jasna.setColor(QPalette::WindowText, QColor("#1f2328"));
    jasna.setColor(QPalette::Button, QColor("#ffffff"));
    jasna.setColor(QPalette::ButtonText, QColor("#1f2328"));
    jasna.setColor(QPalette::Highlight, QColor("#1f6feb"));
    jasna.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    aplikacja.setPalette(jasna);
    aplikacja.setStyleSheet(STYL);

    QMainWindow okno;
    okno.setWindowTitle("Podgląd czytnika NFC");
    okno.resize(1000, 640);

    // ---------------------------------------------------------------- panel boczny
    QFrame* panel = new QFrame;
    panel->setObjectName("panel");
    panel->setFixedWidth(290);
    QVBoxLayout* uklPanel = new QVBoxLayout(panel);
    QLabel* nagPorty = new QLabel("PORTY");
    nagPorty->setObjectName("naglowek");
    QListWidget* widokPortow = new QListWidget;
    widokPortow->setObjectName("porty");
    widokPortow->setMaximumHeight(170);
    QPushButton* polacz = new QPushButton("Połącz");
    polacz->setObjectName("glowny");
    QPushButton* rozlacz = new QPushButton("Rozłącz");
    QPushButton* ping = new QPushButton("PING");
    QPushButton* odswiezPorty = new QPushButton("Odśwież porty");
    QPushButton* wyczysc = new QPushButton("Wyczyść");
    uklPanel->addWidget(nagPorty);
    uklPanel->addWidget(widokPortow);
    for (QPushButton* p : {polacz, rozlacz, ping, odswiezPorty, wyczysc}) uklPanel->addWidget(p);
    uklPanel->addStretch();
    QLabel* podpowiedz = new QLabel("Przy uruchamianiu nie trzymaj tagu na czytniku – start restartuje ESP.");
    podpowiedz->setObjectName("podpowiedz");
    podpowiedz->setWordWrap(true);
    uklPanel->addWidget(podpowiedz);

    // ---------------------------------------------------------------- część główna
    QWidget* glowna = new QWidget;
    QVBoxLayout* uklGlowna = new QVBoxLayout(glowna);
    uklGlowna->setContentsMargins(20, 14, 20, 14);
    QLabel* status = new QLabel;
    status->setObjectName("status");
    QLabel* nagOstatni = new QLabel("OSTATNI TAG");
    nagOstatni->setObjectName("naglowek");
    QLabel* ostatniTag = new QLabel("—");
    ostatniTag->setObjectName("ostatniTag");
    ostatniTag->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QLabel* czasTagu = new QLabel("przyłóż tag do czytnika");
    czasTagu->setObjectName("czasTagu");
    QLabel* liczniki = new QLabel;
    uklGlowna->addWidget(status);
    uklGlowna->addSpacing(8);
    uklGlowna->addWidget(nagOstatni);
    uklGlowna->addWidget(ostatniTag);
    uklGlowna->addWidget(czasTagu);
    uklGlowna->addWidget(liczniki);

    QSplitter* podzial = new QSplitter;
    QWidget* kolLog = new QWidget;
    QVBoxLayout* uklLog = new QVBoxLayout(kolLog);
    uklLog->setContentsMargins(0, 0, 0, 0);
    QLabel* nagLog = new QLabel("LOG");
    nagLog->setObjectName("naglowek");
    QListWidget* log = new QListWidget;
    log->setObjectName("log");
    uklLog->addWidget(nagLog);
    uklLog->addWidget(log);
    QWidget* kolTagi = new QWidget;
    QVBoxLayout* uklTagi = new QVBoxLayout(kolTagi);
    uklTagi->setContentsMargins(0, 0, 0, 0);
    QLabel* nagTagi = new QLabel("TAGI");
    nagTagi->setObjectName("naglowek");
    QTableWidget* tabTagi = new QTableWidget(0, 3);
    tabTagi->setHorizontalHeaderLabels({"UID", "Odczyty", "Ostatnio"});
    tabTagi->verticalHeader()->setVisible(false);
    tabTagi->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tabTagi->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tabTagi->setSelectionMode(QAbstractItemView::NoSelection);
    tabTagi->setShowGrid(false);
    uklTagi->addWidget(nagTagi);
    uklTagi->addWidget(tabTagi);
    podzial->addWidget(kolLog);
    podzial->addWidget(kolTagi);
    podzial->setSizes({430, 260});
    uklGlowna->addWidget(podzial, 1);

    QWidget* srodek = new QWidget;
    QHBoxLayout* uklSrodek = new QHBoxLayout(srodek);
    uklSrodek->setContentsMargins(0, 0, 0, 0);
    uklSrodek->setSpacing(0);
    uklSrodek->addWidget(panel);
    uklSrodek->addWidget(glowna, 1);
    okno.setCentralWidget(srodek);

    // ---------------------------------------------------------------- stan
    PolaczenieCzytnika czytnik;
    QList<QSerialPortInfo> porty;
    int odczyty = 0;
    std::map<QString, std::pair<int, QString>> tagi;   // UID -> (liczba odczytów, godzina)

    auto dodajLog = [&](const QString& tekst, const char* kolor) {
        QListWidgetItem* wpis = new QListWidgetItem(godzina() + "  " + tekst);
        wpis->setForeground(QColor(kolor));
        log->addItem(wpis);
        if (log->count() > 500) delete log->takeItem(0);
        log->scrollToBottom();
    };

    auto odswiezStatus = [&] {
        QString kropka, opis;
        if (!czytnik.polaczony()) {
            kropka = "#cf222e";
            opis = "rozłączony";
        } else if (!czytnik.gotowy()) {
            kropka = "#bf8700";
            opis = "połączony z " + czytnik.nazwaPortu() + ", czekam na READY";
        } else {
            kropka = "#1a7f37";
            opis = "gotowy – " + czytnik.nazwaPortu();
        }
        status->setText("<span style='color:" + kropka + "'>●</span> " + opis);
        liczniki->setText(QString("Odczyty: <b>%1</b>&nbsp;&nbsp;&nbsp;&nbsp;Różne tagi: <b>%2</b>")
                              .arg(odczyty).arg(tagi.size()));
    };

    auto odswiezTagi = [&](const QString& ostatni) {
        tabTagi->setRowCount((int)tagi.size());
        int r = 0;
        for (auto& [uid, dane] : tagi) {
            tabTagi->setItem(r, 0, new QTableWidgetItem(uid));
            tabTagi->setItem(r, 1, new QTableWidgetItem("×" + QString::number(dane.first)));
            tabTagi->setItem(r, 2, new QTableWidgetItem(dane.second));
            QColor kolor = uid == ostatni ? QColor("#1a7f37") : QColor("#1f2328");
            for (int k = 0; k < 3; k++) tabTagi->item(r, k)->setForeground(kolor);
            r++;
        }
    };

    // Każda linia z czytnika trafia do logu w swoim kolorze
    QObject::connect(&czytnik, &PolaczenieCzytnika::liniaOdebrana, [&](const QString& linia) {
        if (linia.startsWith("TAG:")) {
            dodajLog(linia, "#1a7f37");
        } else if (linia == "READY") {
            dodajLog(linia + "  – czytnik gotowy", "#0969da");
        } else if (linia == "PONG") {
            dodajLog(linia, "#0969da");
        } else if (linia.startsWith("ERR:")) {
            dodajLog(linia, "#cf222e");
        } else if (linia.startsWith("INFO:")) {
            dodajLog(linia, "#656d76");
        } else {
            dodajLog(linia, "#8c959f");   // np. komunikaty startowe ESP
        }
        odswiezStatus();
    });
    QObject::connect(&czytnik, &PolaczenieCzytnika::tagOdczytany, [&](const QString& uid) {
        odczyty++;
        tagi[uid].first++;
        tagi[uid].second = godzina();
        ostatniTag->setText(uid);
        czasTagu->setText("odczytany o " + godzina());
        odswiezTagi(uid);
        odswiezStatus();
    });
    QObject::connect(&czytnik, &PolaczenieCzytnika::bladCzytnika, [&](const QString& opis) {
        if (!czytnik.polaczony()) dodajLog("Błąd: " + opis, "#cf222e");
        odswiezStatus();
    });

    auto wczytajPorty = [&] {
        porty = PolaczenieCzytnika::dostepnePorty();
        widokPortow->clear();
        QString portCzytnika = PolaczenieCzytnika::znajdzPort(ustawieniePortu());
        int wybrany = -1;
        for (int i = 0; i < porty.size(); i++) {
            QString etykieta = porty[i].portName();
            if (PolaczenieCzytnika::toCzytnik(porty[i])) etykieta += "   [czytnik]";
            widokPortow->addItem(etykieta);
            if (porty[i].portName() == portCzytnika) wybrany = i;
        }
        widokPortow->setCurrentRow(wybrany >= 0 ? wybrany : 0);
        return wybrany;
    };

    auto polaczZWybranym = [&] {
        int r = widokPortow->currentRow();
        if (r < 0 || r >= porty.size()) {
            dodajLog("Brak portu do połączenia", "#cf222e");
            return;
        }
        QString nazwa = porty[r].portName();
        QString blad;
        if (czytnik.polacz(nazwa, &blad)) {
            dodajLog("Połączono z " + nazwa + " – czekam na READY (ESP się restartuje)", "#9a6700");
        } else {
            dodajLog("Nie można połączyć z " + nazwa + ": " + blad, "#cf222e");
        }
        odswiezStatus();
    };

    QObject::connect(polacz, &QPushButton::clicked, polaczZWybranym);
    QObject::connect(rozlacz, &QPushButton::clicked, [&] {
        czytnik.rozlacz();
        dodajLog("Rozłączono", "#9a6700");
        odswiezStatus();
    });
    QObject::connect(ping, &QPushButton::clicked, [&] {
        if (czytnik.wyslij("PING")) {
            dodajLog("→ PING", "#9a6700");
        } else {
            dodajLog("Nie wysłano PING – brak połączenia", "#cf222e");
        }
    });
    QObject::connect(odswiezPorty, &QPushButton::clicked, [&] {
        int znaleziony = wczytajPorty();
        dodajLog(QString("Znaleziono portów: %1, czytnik: %2")
                     .arg(porty.size())
                     .arg(znaleziony < 0 ? "brak" : porty[znaleziony].portName()),
                 "#9a6700");
    });
    QObject::connect(wyczysc, &QPushButton::clicked, [&] {
        log->clear();
        tagi.clear();
        odczyty = 0;
        ostatniTag->setText("—");
        czasTagu->setText("przyłóż tag do czytnika");
        odswiezTagi("");
        odswiezStatus();
    });

    // ---------------------------------------------------------------- start
    if (wczytajPorty() >= 0) {
        polaczZWybranym();
    } else {
        dodajLog("Nie znaleziono czytnika – podłącz go i kliknij „Odśwież porty”", "#cf222e");
    }
    odswiezStatus();
    okno.show();

    // Tryb testowy: zrzut okna po kilku sekundach pracy z czytnikiem
    if (argc >= 3 && QString(argv[1]) == "--zrzut") {
        QString plik = argv[2];
        int sekundy = argc >= 4 ? QString(argv[3]).toInt() : 15;
        QTimer::singleShot(sekundy * 1000, [&, plik] {
            okno.grab().save(plik);
            aplikacja.quit();
        });
    }

    return aplikacja.exec();
}
