// Prosty wykres słupkowy kwot: jedna seria, oś od zera, najwyższy słupek podpisany, reszta w podpowiedzi pod myszą.
// Te same liczby są w podglądzie raportu pod wykresem.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – własny widget rysowany przez QPainter.

#pragma once

#include <QWidget>
#include <vector>

#include "raporty/raport.h"

class WykresSlupkowy : public QWidget {
    Q_OBJECT

public:
    explicit WykresSlupkowy(QWidget* rodzic = nullptr);

    void ustaw(const std::vector<Raport::Slupek>& slupki);   // puste = wykres znika

protected:
    void paintEvent(QPaintEvent* zdarzenie) override;
    void mouseMoveEvent(QMouseEvent* zdarzenie) override;
    void leaveEvent(QEvent* zdarzenie) override;

private:
    QRectF pole() const;             // miejsce na słupki, bez osi i podpisów
    double szerokoscPasa() const;    // miejsce jednego słupka
    double maksimum() const;         // okrągły koniec osi

    std::vector<Raport::Slupek> m_slupki;
    int m_wskazany = -1;
};
