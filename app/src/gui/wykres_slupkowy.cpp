#include "gui/wykres_slupkowy.h"

#include <algorithm>
#include <cmath>

#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

namespace {

constexpr int LINIE = 4;   // linie pomocnicze nad osią

QString zlote(double kwota)
{
    return QLocale(QLocale::Polish).toString(kwota, 'f', 0);
}

}  // namespace

WykresSlupkowy::WykresSlupkowy(QWidget* rodzic) : QWidget(rodzic)
{
    setFixedHeight(210);
    setMouseTracking(true);
    hide();
}

void WykresSlupkowy::ustaw(const std::vector<Raport::Slupek>& slupki)
{
    m_slupki = slupki;
    m_wskazany = -1;
    setVisible(!m_slupki.empty());
    update();
}

QRectF WykresSlupkowy::pole() const
{
    const int os = fontMetrics().horizontalAdvance(zlote(maksimum())) + 12;
    const int wiersz = fontMetrics().height();
    return QRectF(os, 2.0 * wiersz + 6, width() - os - 8, height() - 3.0 * wiersz - 14);
}

double WykresSlupkowy::szerokoscPasa() const
{
    return pole().width() / double(m_slupki.size());
}

double WykresSlupkowy::maksimum() const
{
    double najwiecej = 0.0;
    for (const Raport::Slupek& s : m_slupki) najwiecej = std::max(najwiecej, s.wartosc);
    if (najwiecej <= 0) return LINIE;
    const double krok = najwiecej / LINIE;
    const double rzad = std::pow(10.0, std::floor(std::log10(krok)));
    for (double mnoznik : {1.0, 2.0, 2.5, 5.0, 10.0}) {
        if (krok <= mnoznik * rzad && mnoznik * rzad >= 1.0) return LINIE * mnoznik * rzad;
    }
    return LINIE * 10.0 * rzad;
}

void WykresSlupkowy::paintEvent(QPaintEvent*)
{
    if (m_slupki.empty()) return;
    // Osobne kolory dla jasnego i ciemnego motywu
    const bool ciemny = palette().window().color().lightness() < 128;
    const QColor slupek(ciemny ? "#338ced" : "#257de0");
    const QColor siatka(ciemny ? "#454545" : "#d8d8d8");
    const QColor opis(ciemny ? "#b0b0b0" : "#5a5a5a");
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF pole = this->pole();
    const double maks = maksimum();
    const int wiersz = fontMetrics().height();

    p.setPen(palette().windowText().color());
    p.drawText(QRectF(0, 0, width(), wiersz), Qt::AlignLeft, "Przychód [zł]");
    for (int i = 0; i <= LINIE; ++i) {
        const double y = std::round(pole.bottom() - pole.height() * i / LINIE) + 0.5;
        p.setPen(QPen(siatka, 1));
        p.drawLine(QPointF(pole.left(), y), QPointF(pole.right(), y));
        p.setPen(opis);
        p.drawText(QRectF(0, y - wiersz / 2.0, pole.left() - 8, wiersz), Qt::AlignRight | Qt::AlignVCenter, zlote(maks * i / LINIE));
    }

    const double pas = szerokoscPasa();
    const double grubosc = std::max(1.0, std::min(24.0, pas - 2.0));   // 2 px odstępu między słupkami
    const auto najwyzszy = std::max_element(m_slupki.begin(), m_slupki.end(),
                                            [](const Raport::Slupek& a, const Raport::Slupek& b) { return a.wartosc < b.wartosc; });
    int szerokoscPodpisu = 0;
    for (const Raport::Slupek& s : m_slupki) szerokoscPodpisu = std::max(szerokoscPodpisu, fontMetrics().horizontalAdvance(s.etykieta));
    const int coIle = std::max(1, int(std::ceil((szerokoscPodpisu + 10) / pas)));   // podpisy nie mogą na siebie wchodzić

    for (std::size_t i = 0; i < m_slupki.size(); ++i) {
        const Raport::Slupek& s = m_slupki[i];
        const double srodek = pole.left() + pas * (double(i) + 0.5);
        const double wysokosc = std::max(0.0, pole.height() * s.wartosc / maks);
        if (wysokosc > 0) {
            // Zaokrąglona tylko góra – dół stoi na osi
            const double r = std::min({4.0, grubosc / 2, wysokosc});
            const QRectF ksztalt(srodek - grubosc / 2, pole.bottom() - wysokosc, grubosc, wysokosc);
            QPainterPath sciezka(ksztalt.bottomLeft());
            sciezka.lineTo(ksztalt.left(), ksztalt.top() + r);
            sciezka.quadTo(ksztalt.topLeft(), QPointF(ksztalt.left() + r, ksztalt.top()));
            sciezka.lineTo(ksztalt.right() - r, ksztalt.top());
            sciezka.quadTo(ksztalt.topRight(), QPointF(ksztalt.right(), ksztalt.top() + r));
            sciezka.lineTo(ksztalt.bottomRight());
            sciezka.closeSubpath();
            p.fillPath(sciezka, int(i) == m_wskazany ? slupek.lighter(125) : slupek);
        }
        p.setPen(opis);
        if (i % std::size_t(coIle) == 0) {
            p.drawText(QRectF(srodek - szerokoscPodpisu, pole.bottom() + 5, 2.0 * szerokoscPodpisu, wiersz), Qt::AlignHCenter, s.etykieta);
        }
        if (&s == &*najwyzszy && s.wartosc > 0) {
            p.setPen(palette().windowText().color());
            const QString napis = zlote(s.wartosc);
            const double w = fontMetrics().horizontalAdvance(napis) + 4;
            const double x = std::clamp(srodek - w / 2, pole.left(), std::max(pole.left(), pole.right() - w));
            p.drawText(QRectF(x, pole.bottom() - wysokosc - wiersz - 2, w, wiersz), Qt::AlignCenter, napis);
        }
    }
}

void WykresSlupkowy::mouseMoveEvent(QMouseEvent* zdarzenie)
{
    if (m_slupki.empty()) return;
    const QRectF pole = this->pole();
    const double x = zdarzenie->position().x() - pole.left();
    const int nowy = x < 0 || x >= pole.width() ? -1 : int(x / szerokoscPasa());   // cały pas, nie tylko słupek
    if (nowy != m_wskazany) {
        m_wskazany = nowy;
        update();
    }
    if (nowy < 0) {
        QToolTip::hideText();
        return;
    }
    const Raport::Slupek& s = m_slupki[std::size_t(nowy)];
    QToolTip::showText(zdarzenie->globalPosition().toPoint(),
                       s.opis + ": " + QLocale(QLocale::Polish).toString(s.wartosc, 'f', 2) + " zł", this);
}

void WykresSlupkowy::leaveEvent(QEvent*)
{
    m_wskazany = -1;
    update();
}
