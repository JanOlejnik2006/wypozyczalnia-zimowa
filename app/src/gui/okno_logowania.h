// Okno logowania – wybór pracownika z listy i PIN. Pokazywane przy starcie aplikacji
// i po wybraniu Plik → Zmień pracownika. PIN, który ma tylko jedna osoba, wystarczy bez wybierania jej z listy.
// Jako blokada zasłania program, dopóki ktoś się nie zaloguje.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <vector>

#include "model/pracownik.h"

class QComboBox;
class QLabel;
class QLineEdit;

class OknoLogowania : public QDialog {
    Q_OBJECT

public:
    enum class Rodzaj { Logowanie, Blokada };

    // zaznaczony – login pracownika wybranego na starcie okna
    explicit OknoLogowania(const std::vector<Pracownik>& pracownicy, const QString& zaznaczony = {},
                           QWidget* rodzic = nullptr, Rodzaj rodzaj = Rodzaj::Logowanie);

    void reject() override;   // blokady nie da się zamknąć klawiszem Escape

    // Zalogowany pracownik – po zamknięciu okna z wynikiem Accepted
    const Pracownik& pracownik() const;

private:
    void zaloguj();

    std::vector<Pracownik> m_pracownicy;
    Rodzaj m_rodzaj;
    QComboBox* m_lista = nullptr;
    QLineEdit* m_pin = nullptr;
    QLabel* m_blad = nullptr;
};
