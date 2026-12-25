#include "symulacja/panel_ruchu.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"
#include "symulacja/symulacja_ruchu.h"

namespace {

const char* KOLOR_WYPOZYCZONE = "#0969da";   // jak stany na ekranie Sprzęt
const char* KOLOR_WOLNE = "#1a7f37";
const char* KOLOR_UWAGA = "#bc4c00";
const char* KOLOR_SZARY = "#6e7781";

// Drugorzędny tekst: kolor między tekstem a tłem, więc czytelny w jasnym i w ciemnym motywie
QString kolorDodatkowy(const QPalette& paleta)
{
    const QColor tekst = paleta.color(QPalette::Text);
    const QColor tlo = paleta.color(QPalette::Base);
    const auto miedzy = [](int a, int b) { return (3 * a + 2 * b) / 5; };
    return QColor(miedzy(tekst.red(), tlo.red()), miedzy(tekst.green(), tlo.green()), miedzy(tekst.blue(), tlo.blue())).name();
}

QString kolorWpisu(ZdarzenieRuchu::Wpis::Rodzaj rodzaj)
{
    using Rodzaj = ZdarzenieRuchu::Wpis::Rodzaj;
    switch (rodzaj) {
    case Rodzaj::Wypozyczenie: return KOLOR_WYPOZYCZONE;
    case Rodzaj::Zwrot: return KOLOR_WOLNE;
    case Rodzaj::Oplata: return KOLOR_UWAGA;
    case Rodzaj::Inne: return KOLOR_SZARY;
    }
    return KOLOR_SZARY;
}

QLabel* duzaLiczba(const QString& kolor)
{
    auto* etykieta = new QLabel("0");
    etykieta->setAlignment(Qt::AlignCenter);
    etykieta->setStyleSheet(QString("font-size: 26px; font-weight: bold; color: %1;").arg(kolor));
    return etykieta;
}

}  // namespace

PanelRuchu::PanelRuchu(const Wypozyczalnia& wypozyczalnia, SymulacjaRuchu& symulacja, QWidget* rodzic)
    : QWidget(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    // --- Sterowanie ---
    auto* pauza = new QPushButton("Wstrzymaj");
    auto* tempo = new QComboBox;
    tempo->addItem("Spokojnie", 8000);
    tempo->addItem("Normalnie", 3000);
    tempo->addItem("Szybko", 1000);
    const int razy = std::max(20, symulacja.przyspieszenie());
    tempo->addItem(QString("Zegar %1× szybszy").arg(razy), -razy);   // ujemne = przyspieszenie, nie odstęp
    tempo->setCurrentIndex(tempo->findData(symulacja.przyspieszenie() > 1 ? -razy : symulacja.odstep()));
    auto* sterowanie = new QHBoxLayout;
    sterowanie->addWidget(pauza);
    sterowanie->addWidget(tempo, 1);

    // --- Liczby ---
    m_wypozyczone = duzaLiczba(KOLOR_WYPOZYCZONE);
    m_wolne = duzaLiczba(KOLOR_WOLNE);
    m_poTerminie = duzaLiczba(KOLOR_UWAGA);
    auto* liczby = new QGridLayout;
    liczby->setVerticalSpacing(0);
    const std::pair<QLabel*, const char*> kolumny[] = {
        {m_wypozyczone, "szt. u klientów"}, {m_wolne, "szt. wolnych"}, {m_poTerminie, "po terminie"}};
    for (int i = 0; i < 3; ++i) {
        auto* podpis = new QLabel(kolumny[i].second);
        podpis->setAlignment(Qt::AlignCenter);
        liczby->addWidget(kolumny[i].first, 0, i);
        liczby->addWidget(podpis, 1, i);
        liczby->setColumnStretch(i, 1);
    }

    // --- Jaka część każdego typu jest u klientów ---
    auto* typy = new QGridLayout;
    for (const QString& typ : m_wypozyczalnia.cennik().typy()) {
        auto* pasek = new QProgressBar;
        pasek->setRange(0, 100);
        pasek->setTextVisible(false);
        pasek->setFixedHeight(10);
        pasek->setStyleSheet(QString("QProgressBar { border: none; border-radius: 5px; background: rgba(128, 128, 128, 60); }"
                                     "QProgressBar::chunk { border-radius: 5px; background: %1; }").arg(KOLOR_WYPOZYCZONE));
        auto* procent = new QLabel;
        procent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        procent->setMinimumWidth(procent->fontMetrics().horizontalAdvance("100 %"));
        connect(pasek, &QProgressBar::valueChanged, procent, [procent](int ile) { procent->setText(QString("%1 %").arg(ile)); });
        const int wiersz = typy->rowCount();
        typy->addWidget(new QLabel(typ), wiersz, 0);
        typy->addWidget(pasek, wiersz, 1);
        typy->addWidget(procent, wiersz, 2);
        m_zajete.insert(typ, pasek);
    }
    typy->setColumnStretch(1, 1);

    m_dzis = new QLabel;
    m_dzis->setWordWrap(true);

    m_lista = new QTextEdit;
    m_lista->setReadOnly(true);
    m_lista->setPlaceholderText("Pierwsze zdarzenia za chwilę…");

    auto* uwaga = new QLabel("Dane na niby. Prawdziwe zostają nietknięte i wrócą po pokazie.");
    uwaga->setWordWrap(true);

    auto* uklad = new QVBoxLayout(this);
    uklad->addLayout(sterowanie);
    uklad->addSpacing(6);
    uklad->addLayout(liczby);
    uklad->addSpacing(6);
    uklad->addLayout(typy);
    uklad->addSpacing(6);
    uklad->addWidget(m_dzis);
    uklad->addWidget(m_lista, 1);
    uklad->addWidget(uwaga);

    connect(pauza, &QPushButton::clicked, this, [pauza, &symulacja] {
        symulacja.dziala() ? symulacja.wstrzymaj() : symulacja.uruchom();
        pauza->setText(symulacja.dziala() ? "Wstrzymaj" : "Wznów");
    });
    connect(tempo, &QComboBox::currentIndexChanged, this, [tempo, &symulacja] {
        const int wybrane = tempo->currentData().toInt();
        symulacja.ustawPrzyspieszenie(wybrane < 0 ? -wybrane : 1);
        if (wybrane > 0) symulacja.ustawOdstep(wybrane);
    });
    connect(&symulacja, &SymulacjaRuchu::zdarzenie, this, &PanelRuchu::dopisz);

    auto* co_sekunde = new QTimer(this);
    connect(co_sekunde, &QTimer::timeout, this, &PanelRuchu::odswiez);
    co_sekunde->start(1000);
    odswiez();
}

void PanelRuchu::odswiez()
{
    QMap<QString, std::pair<int, int>> wgTypu;   // u klientów, wszystkich sprawnych
    int uKlientow = 0;
    int wolnych = 0;
    for (const std::unique_ptr<Sprzet>& sztuka : m_wypozyczalnia.sprzet()) {
        const bool wypozyczona = sztuka->stan() == StanSprzetu::Wypozyczony;
        if (sztuka->lokalizacja() != m_wypozyczalnia.oddzial() || (!wypozyczona && !sztuka->dostepny())) continue;
        ++(wypozyczona ? uKlientow : wolnych);
        if (wypozyczona) ++wgTypu[sztuka->typ()].first;
        ++wgTypu[sztuka->typ()].second;
    }
    m_wypozyczone->setText(QString::number(uKlientow));
    m_wolne->setText(QString::number(wolnych));
    m_poTerminie->setText(QString::number(m_wypozyczalnia.przeterminowane().size()));
    for (auto pasek = m_zajete.cbegin(); pasek != m_zajete.cend(); ++pasek) {
        const auto [ile, wszystkich] = wgTypu.value(pasek.key());
        pasek.value()->setValue(wszystkich ? 100 * ile / wszystkich : 0);
    }

    const QDate dzis = m_wypozyczalnia.zegar().dzis();
    int wypozyczen = 0;
    int zwrotow = 0;
    double przychod = 0.0;
    for (const Wypozyczenie& w : m_wypozyczalnia.wypozyczenia()) {
        if (w.dataOd() == dzis) {
            ++wypozyczen;
            przychod += w.sumaCen();
        }
        bool oddane = false;
        for (const Wypozyczenie::Pozycja& p : w.pozycje()) {
            if (p.dataZwrotu() != dzis) continue;
            oddane = true;
            przychod += p.kara();
        }
        if (oddane) ++zwrotow;
    }
    m_dzis->setText(QString("Dzisiaj: wypożyczeń <b>%1</b>, zwrotów <b>%2</b>, przychód <b>%3</b>")
                        .arg(wypozyczen).arg(zwrotow).arg(zl(przychod)));
}

void PanelRuchu::dopisz(const ZdarzenieRuchu::Wpis& wpis)
{
    const QString szary = kolorDodatkowy(m_lista->palette());
    QString html = QString("<p style='margin: 0 0 8px 0'><span style='color:%1'>●</span> <b>%2</b> <span style='color:%3'>%4</span><br>%5")
                       .arg(kolorWpisu(wpis.rodzaj), wpis.tytul.toHtmlEscaped(), szary, wpis.czas.toString("HH:mm:ss"),
                            wpis.opis.toHtmlEscaped());
    if (!wpis.sprzet.isEmpty()) {
        html += QString("<br><span style='color:%1'>%2</span>").arg(szary, wpis.sprzet.toHtmlEscaped());
    }
    m_wpisy.prepend(html + "</p>");
    if (m_wpisy.size() > MAKS_WPISOW) m_wpisy.removeLast();

    const int przewiniecie = m_lista->verticalScrollBar()->value();
    m_lista->setHtml(m_wpisy.join(QString()));
    m_lista->verticalScrollBar()->setValue(przewiniecie);
    odswiez();
}
