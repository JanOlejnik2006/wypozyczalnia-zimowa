// Ekran Raporty: wybór raportu, podgląd jego treści i zapis do pliku .txt albo .csv (Excel) w app/raporty/.
// Raport, który ma okres (przychód), dostaje wybór: dziś, tydzień, miesiąc albo własne daty.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – ekran trzyma raporty jako std::unique_ptr<Raport> i woła tytul(), tekst(), zapisz(),
//                   nie wiedząc, który to raport;
//   - RAPORT Z DZIAŁANIA PROGRAMU DO PLIKU TEKSTOWEGO – przycisk „Zapisz do pliku”.
//
// Raporty dodaje main.cpp przez dodajRaport().

#pragma once

#include <QWidget>
#include <memory>
#include <vector>

#include "raporty/raport.h"

class QComboBox;
class QDateEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class WykresSlupkowy;
class Wypozyczalnia;

class EkranRaporty : public QWidget {
    Q_OBJECT

public:
    explicit EkranRaporty(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void dodajRaport(std::unique_ptr<Raport> raport);
    void pokazPodglad();

    static constexpr const char* FOLDER = "raporty";   // względem app/

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    const Raport* wybrany() const;
    enum class Plik { Tekst, Excel };
    void zapisz(Plik rodzaj);
    void zmienOkres();   // ustawia daty wg wybranej pozycji

    Wypozyczalnia& m_wypozyczalnia;
    std::vector<std::unique_ptr<Raport>> m_raporty;

    QListWidget* m_lista = nullptr;
    WykresSlupkowy* m_wykres = nullptr;
    QPlainTextEdit* m_podglad = nullptr;
    QWidget* m_okresRaportu = nullptr;
    QComboBox* m_okres = nullptr;
    QDateEdit* m_od = nullptr;
    QDateEdit* m_do = nullptr;
    QPushButton* m_excel = nullptr;
    QPushButton* m_zapisz = nullptr;
};
