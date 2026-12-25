// Pasek „jak klient płaci”: gotówka albo karta, a przy gotówce ile dał i ile wydać reszty.

#pragma once

#include <QWidget>

#include "model/platnosc.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;

class PasekPlatnosci : public QWidget {
    Q_OBJECT

public:
    explicit PasekPlatnosci(QWidget* rodzic = nullptr);

    void ustawKwote(double kwota);   // ujemna = do oddania klientowi; wtedy bez pola „Klient dał”
    FormaPlatnosci forma() const;
    void wyczysc();                  // z powrotem gotówka, puste „Klient dał”

private:
    void przelicz();

    double m_kwota = 0.0;
    QComboBox* m_forma = nullptr;
    QLabel* m_opisDal = nullptr;
    QDoubleSpinBox* m_dal = nullptr;
    QLabel* m_reszta = nullptr;
};
