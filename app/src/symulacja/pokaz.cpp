#include "symulacja/pokaz.h"

#include <QAbstractItemView>
#include <QDockWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollBar>

#include "gui/okno_glowne.h"
#include "logika/wypozyczalnia.h"
#include "symulacja/dane_pokazu.h"
#include "symulacja/panel_ruchu.h"
#include "symulacja/repozytorium_pokazu.h"
#include "symulacja/symulacja_ruchu.h"

Pokaz::Pokaz(OknoGlowne& okno, Wypozyczalnia& wypozyczalnia, RepozytoriumPokazu& repozytorium, KolejkaSync* kolejka,
             Zegar& zegar)
    : m_okno(okno), m_wypozyczalnia(wypozyczalnia), m_repozytorium(repozytorium), m_kolejka(kolejka), m_zegar(zegar)
{
    m_menu = new QMenu("Symulacja &ruchu", &m_okno);
    m_przelacz = m_menu->addAction("Zacznij pokaz", this, &Pokaz::przelacz);
    m_szybki = m_menu->addAction(QString("Zacznij pokaz z zegarem %1× szybszym").arg(SZYBKO), this, [this] { zacznij(SZYBKO); });
    m_okno.dodajMenuDebug(m_menu);
    connect(&m_okno, &OknoGlowne::trybDebugZmieniony, this, [this](bool debug) {
        if (!debug && trwa()) zakoncz();   // poza debugiem zawsze prawdziwe dane
    });
}

Pokaz::~Pokaz() = default;

void Pokaz::dodajEkran(QWidget* ekran, const std::function<void()>& odswiez)
{
    m_ekrany.emplace_back(ekran, odswiez);
}

bool Pokaz::trwa() const
{
    return m_dane != nullptr;
}

SymulacjaRuchu* Pokaz::symulacja() const
{
    return m_symulacja.get();
}

void Pokaz::przelacz()
{
    if (!trwa()) {
        zacznij();
        return;
    }
    QMessageBox pytanie(QMessageBox::Question, "Koniec pokazu",
                        "Wrócić do prawdziwych danych?\n\nWymyślony sprzęt i wszystko, co zrobiono w czasie pokazu, zniknie.",
                        QMessageBox::NoButton, &m_okno);
    const QPushButton* tak = pytanie.addButton("Zakończ pokaz", QMessageBox::AcceptRole);
    pytanie.addButton("Pokazuj dalej", QMessageBox::RejectRole);
    pytanie.exec();
    if (pytanie.clickedButton() == tak) zakoncz();
}

bool Pokaz::zacznij(int przyspieszenie)
{
    if (trwa()) {
        return true;
    }
    QStringList pracownicy;
    std::vector<Pracownik> zaloga;
    if (m_repozytorium.wczytajPracownikow(zaloga)) {
        for (const Pracownik& pracownik : zaloga) pracownicy << pracownik.login();
    }
    const auto dane = std::make_shared<DanePokazu>(m_wypozyczalnia, pracownicy, QRandomGenerator::global()->generate());

    m_repozytorium.zacznij(dane);
    QString blad;
    if (!m_wypozyczalnia.wczytaj(&blad)) {   // w pamięci zostały prawdziwe dane, więc zapisywanie wraca
        m_repozytorium.zakoncz();
        m_okno.pokazKomunikat("Nie udało się zacząć pokazu: " + blad, true);
        return false;
    }
    m_wypozyczalnia.ustawKolejke(nullptr);
    m_dane = dane;

    m_symulacja = std::make_unique<SymulacjaRuchu>(m_wypozyczalnia, m_dane, pracownicy, m_zegar);
    m_symulacja->ustawPrzyspieszenie(przyspieszenie);
    connect(m_symulacja.get(), &SymulacjaRuchu::zdarzenie, this, &Pokaz::odswiezEkrany);

    m_dok = new QDockWidget("Ruch na żywo", &m_okno);
    m_dok->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_dok->setWidget(new PanelRuchu(m_wypozyczalnia, *m_symulacja));
    m_okno.addDockWidget(Qt::RightDockWidgetArea, m_dok);
    m_okno.resizeDocks({m_dok}, {SZEROKOSC_PANELU}, Qt::Horizontal);
    m_menu->addAction(m_dok->toggleViewAction());

    m_przelacz->setText("Zakończ pokaz…");
    m_szybki->setVisible(false);
    m_tytulOkna = m_okno.windowTitle();
    m_okno.setWindowTitle(m_tytulOkna + " (POKAZ)");
    emit zmieniono(true);
    odswiezEkrany();
    m_okno.pokazKomunikat(QString("Pokaz: doszło %1 szt. sprzętu, %2 klientów i %3 wypożyczeń")
                              .arg(m_dane->sprzet().size()).arg(m_dane->klienci().size()).arg(m_dane->wypozyczenia().size()));
    m_symulacja->uruchom();
    return true;
}

bool Pokaz::zakoncz()
{
    if (!trwa()) {
        return true;
    }
    m_symulacja->wstrzymaj();

    m_repozytorium.zakoncz();
    QString blad;
    if (!m_wypozyczalnia.wczytaj(&blad)) {
        // W pamięci dalej są dane pokazu, więc nie mogą się zapisać w prawdziwych plikach
        m_repozytorium.zacznij(m_dane);
        m_okno.pokazKomunikat("Nie udało się wrócić do prawdziwych danych: " + blad, true);
        return false;
    }
    m_wypozyczalnia.ustawKolejke(m_kolejka);

    delete m_dok;   // z panelem, który korzysta z symulacji
    m_dok = nullptr;
    m_symulacja.reset();
    m_dane.reset();

    m_przelacz->setText("Zacznij pokaz");
    m_szybki->setVisible(true);
    m_okno.setWindowTitle(m_tytulOkna);
    emit zmieniono(false);
    odswiezEkrany();
    m_okno.pokazKomunikat("Koniec pokazu, znowu prawdziwe dane");
    return true;
}

void Pokaz::odswiezEkrany()
{
    for (const auto& [ekran, odswiez] : m_ekrany) {
        if (!ekran->isVisible()) {
            continue;
        }
        // Odświeżenie buduje tabele od nowa, a lista nie może uciekać komuś, kto ją właśnie ogląda
        struct Przewiniecie {
            QAbstractScrollArea* obszar;
            int pion;
            int poziom;
        };
        std::vector<Przewiniecie> przewiniecia;
        for (QAbstractScrollArea* obszar : ekran->findChildren<QAbstractScrollArea*>()) {
            przewiniecia.push_back({obszar, obszar->verticalScrollBar()->value(), obszar->horizontalScrollBar()->value()});
        }
        odswiez();
        for (const Przewiniecie& p : przewiniecia) {
            if (auto* widok = qobject_cast<QAbstractItemView*>(p.obszar)) widok->doItemsLayout();   // od razu, nie przy rysowaniu
            p.obszar->verticalScrollBar()->setValue(p.pion);
            p.obszar->horizontalScrollBar()->setValue(p.poziom);
        }
    }
}
