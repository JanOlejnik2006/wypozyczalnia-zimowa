// Pokaz na prezentację: menu „Symulacja ruchu” w trybie debugowania. Dokłada do wypożyczalni duży wymyślony magazyn
// i uruchamia ruch na żywo (SymulacjaRuchu) z panelem z boku okna (PanelRuchu).
//
// Wymagania prowadzącego:
//   - POLIMORFIZM – Wypozyczalnia dostaje w czasie pokazu inne dane przez to samo Repozytorium&.
//
// Prawdziwe dane są bezpieczne: RepozytoriumPokazu niczego w tym czasie nie zapisuje, a Wypozyczalnia nie ma kolejki,
// więc nic nie idzie na serwer. Koniec pokazu wczytuje dane z plików od nowa, razem z wymyślonymi znika też to,
// co w tym czasie zrobiono ręcznie.

#pragma once

#include <QObject>
#include <functional>
#include <memory>
#include <vector>

class DanePokazu;
class KolejkaSync;
class OknoGlowne;
class QAction;
class QDockWidget;
class QMenu;
class QWidget;
class RepozytoriumPokazu;
class SymulacjaRuchu;
class Wypozyczalnia;
class Zegar;

class Pokaz : public QObject {
    Q_OBJECT

public:
    // kolejka – synchronizacja z serwerem, odłączana na czas pokazu; nullptr = program działa bez niej
    Pokaz(OknoGlowne& okno, Wypozyczalnia& wypozyczalnia, RepozytoriumPokazu& repozytorium, KolejkaSync* kolejka, Zegar& zegar);
    ~Pokaz() override;

    // Ekran, który zmienia się na żywo, dopóki jest widoczny (schowany odświeży się sam, gdy się pokaże)
    void dodajEkran(QWidget* ekran, const std::function<void()>& odswiez);

    bool trwa() const;
    SymulacjaRuchu* symulacja() const;   // nullptr = pokaz nie trwa

    bool zacznij(int przyspieszenie = 1);   // 20 = ruch jak naprawdę, z zegarem 20 razy szybszym
    bool zakoncz();

signals:
    void zmieniono(bool trwa);

private:
    static constexpr int SZEROKOSC_PANELU = 280;

    static constexpr int SZYBKO = 20;

    void przelacz();   // z menu; przed zakończeniem pyta
    void odswiezEkrany();

    OknoGlowne& m_okno;
    Wypozyczalnia& m_wypozyczalnia;
    RepozytoriumPokazu& m_repozytorium;
    KolejkaSync* m_kolejka;
    Zegar& m_zegar;
    std::vector<std::pair<QWidget*, std::function<void()>>> m_ekrany;
    std::shared_ptr<DanePokazu> m_dane;
    std::unique_ptr<SymulacjaRuchu> m_symulacja;
    QMenu* m_menu = nullptr;
    QAction* m_przelacz = nullptr;
    QAction* m_szybki = nullptr;
    QDockWidget* m_dok = nullptr;
    QString m_tytulOkna;
};
