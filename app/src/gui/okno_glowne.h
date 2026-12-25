// Okno główne aplikacji: zakładki z ekranami, panel czytnika NFC, pasek stanu, ustawienia.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – oba czytniki (NFC i wpisywanie UID) obsługiwane przez Czytnik*;
//                   okno nie wie, skąd pochodzi UID.
//
// Tryby:
//   - produkcyjny (domyślny przy każdym starcie) – tak, jak aplikacja działa w wypożyczalni;
//   - debugowania – Ustawienia → Tryb debugowania, kod 1234. Dochodzą: symulacja czasu, symulacja ruchu
//     (symulacja/pokaz.h) i wpisywanie UID ręcznie (udawany skan, działa równolegle z czytnikiem NFC).
//     Wyłączenie przywraca prawdziwą datę i prawdziwe dane. Tryb się nie zapamiętuje.
//
// Ekrany (Wypożyczenie, Zwrot, Inne oddziały – Jan; reszta – Mati) to osobne
// klasy widoków. Na start są zaślepki; gotowy ekran wstawia się przez ustawEkran().
// Ekrany, które obsługują skanowanie, łączą się z sygnałem tagZeskanowany. Przy otwartym okienku skan dostaje tylko ono
// (OdbiorcaSkanu), a gdy go nie przyjmuje, zostaje pominięty z komunikatem.

#pragma once

#include <QMainWindow>

#include "czytnik/czytnik.h"

class QAction;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QTabWidget;
class QTimer;
class CzytnikKlawiatura;
class CzytnikSerial;
class Zegar;

class OknoGlowne : public QMainWindow {
    Q_OBJECT

public:
    enum class Ekran {
        Dzis,
        Wypozyczenie,
        Rezerwacje,
        Zwrot,
        Sprzet,
        Klienci,
        Przeterminowane,
        Oddzialy,
        Raporty,
    };

    // portCzytnika – port_czytnika z config.txt ("auto" albo nazwa portu)
    OknoGlowne(const QString& oddzial, const QString& portCzytnika, Zegar& zegar,
               QWidget* rodzic = nullptr);

    // Podmienia zaślepkę ekranu na gotowy widok (okno przejmuje go na własność)
    void ustawEkran(Ekran ekran, QWidget* widok);
    Ekran aktualnyEkran() const;
    void przejdzDo(Ekran ekran);
    void ustawLicznik(Ekran ekran, int ile);   // liczba na zakładce, np. „Rezerwacje (2)”; 0 = bez liczby

    // Komunikat w pasku stanu (na dole po lewej); blad = także duży czerwony pasek pod zakładkami i dźwięk
    void pokazKomunikat(const QString& tekst, bool blad = false);

    // Pasek stanu: serwer i kolejka synchronizacji, np. "Serwer: offline · w kolejce: 3";
    // problem = na pomarańczowo, szczegoly w podpowiedzi
    void ustawStanSerwera(const QString& tekst, bool problem, const QString& szczegoly = {});

    // Pasek stanu: kto jest zalogowany
    void ustawPracownika(const QString& nazwa);

    bool trybDebug() const;
    void ustawTrybDebug(bool wlaczony);
    void dodajMenuDebug(QMenu* menu);          // menu widoczne tylko w trybie debugowania

    static constexpr const char* KOD_DEBUG = "1234";

signals:
    void tagZeskanowany(const QString& uid);   // z czytnika NFC albo (w debugu) wpisany ręcznie
    void ekranZmieniony(OknoGlowne::Ekran ekran);
    void trybDebugZmieniony(bool wlaczony);
    void zmianaPracownika();                   // menu Plik → Zmień pracownika
    void zmianaPinu();                         // menu Plik → Zmień swój PIN
    void blokowanie();                         // Plik → Zablokuj
    void przywracanieKopii();                  // Plik → Przywróć dane z kopii
    void zmianaCennika();                      // Ustawienia → Cennik i godziny otwarcia
    void kodZapasowy();                        // Ustawienia → Kod zapasowy do danych
    void listaPracownikow();                   // Ustawienia → Pracownicy
    void skan();                               // każdy odczytany tag, także przy otwartym okienku

private:
    void zbudujMenu();
    void zbudujMenuWygladu(QMenu* ustawienia);
    void zbudujZakladki();
    QWidget* zbudujPanelCzytnika();
    void zbudujPasekStanu();

    void przelaczTrybDebug();                  // menu: pyta o kod albo wyłącza
    void wprowadzUidRecznie();
    void obsluzTag(const QString& uid);
    void odswiezStanCzytnika(Czytnik::Stan stan, const QString& opis);
    void odswiezDate();
    void przesunZegarOWybrane();

    Zegar& m_zegar;
    QString m_oddzial;
    bool m_debug = false;

    CzytnikSerial* m_czytnikNfc = nullptr;
    CzytnikKlawiatura* m_wpisywanieUid = nullptr;

    QTabWidget* m_zakladki = nullptr;
    QAction* m_akcjaDebug = nullptr;
    QList<QMenu*> m_menuDebug;

    QFrame* m_panelCzytnika = nullptr;
    QLabel* m_stanCzytnika = nullptr;
    QPushButton* m_polaczPonownie = nullptr;
    QWidget* m_debugUid = nullptr;             // pole i przycisk wpisywania UID (tylko debug)
    QLineEdit* m_poleUid = nullptr;
    QLabel* m_ostatniTag = nullptr;

    static constexpr int CZAS_BLEDU_MS = 8000;
    QLabel* m_blad = nullptr;                  // duży komunikat o odmowie; znika po czasie albo po kolejnym skanie
    QTimer* m_koniecBledu = nullptr;
    QLabel* m_komunikat = nullptr;
    QLabel* m_znacznikDebug = nullptr;
    QLabel* m_stanPracownika = nullptr;
    QLabel* m_stanOddzialu = nullptr;
    QLabel* m_stanSerwera = nullptr;
    QLabel* m_stanDaty = nullptr;
};
