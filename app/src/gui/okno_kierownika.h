// Ustawienie kierownika, zanim program się otworzy: gdy na liście nie ma żadnego albo ma on łatwy PIN (np. przykładowy).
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
    // login – kierownik, który ma tylko zmienić PIN; pusty = wybór osoby z listy albo nowa
    explicit OknoKierownika(Zaplecze& zaplecze, const QString& login = {}, QWidget* rodzic = nullptr);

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
