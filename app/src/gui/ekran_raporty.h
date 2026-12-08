// Ekran Raporty: wybór raportu, podgląd jego treści i zapis do pliku .txt w app/raporty/.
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

class QListWidget;
class QPlainTextEdit;
class QPushButton;
class Wypozyczalnia;

class EkranRaporty : public QWidget {
    Q_OBJECT

public:
    explicit EkranRaporty(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void dodajRaport(std::unique_ptr<Raport> raport);

    static constexpr const char* FOLDER = "raporty";   // względem app/

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    const Raport* wybrany() const;
    void pokazPodglad();
    void zapisz();

    Wypozyczalnia& m_wypozyczalnia;
    std::vector<std::unique_ptr<Raport>> m_raporty;

    QListWidget* m_lista = nullptr;
    QPlainTextEdit* m_podglad = nullptr;
    QPushButton* m_zapisz = nullptr;
};
