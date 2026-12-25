// Ustawienie administratora, zanim program się otworzy: gdy na liście nie ma nikogo z uprawnieniami.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class Zaplecze;

class OknoKierownika : public QDialog {
    Q_OBJECT

public:
    explicit OknoKierownika(Zaplecze& zaplecze, QWidget* rodzic = nullptr);

private:
    void zapisz();

    Zaplecze& m_zaplecze;
    QComboBox* m_kto = nullptr;
    QLineEdit* m_imie = nullptr;
    QLineEdit* m_nazwisko = nullptr;
    QLineEdit* m_login = nullptr;
    QLineEdit* m_pin = nullptr;
    QLineEdit* m_powtorz = nullptr;
    QLabel* m_blad = nullptr;
};
