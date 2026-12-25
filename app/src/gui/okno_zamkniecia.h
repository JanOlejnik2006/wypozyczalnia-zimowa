// Zamknięcie dnia: ile gotówki powinno być w kasie według zapisanych płatności, ile jest i jaka wychodzi różnica.
// Liczą się płatności od poprzedniego zamknięcia; historia jest w raporcie „Zamknięcia dnia”.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QDoubleSpinBox;
class QLabel;
class Zaplecze;

class OknoZamkniecia : public QDialog {
    Q_OBJECT

public:
    explicit OknoZamkniecia(Zaplecze& zaplecze, QWidget* rodzic = nullptr);

private:
    void przelicz();
    void zamknij();

    Zaplecze& m_zaplecze;
    double m_gotowka = 0.0;
    QDoubleSpinBox* m_naStart = nullptr;
    QDoubleSpinBox* m_jest = nullptr;
    QLabel* m_powinno = nullptr;
    QLabel* m_roznica = nullptr;
};
