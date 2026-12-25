// Pytanie o niższą karę niż w cenniku: kwota i powód. Regulamin pozwala na to, gdy spóźnienie nie było
// z winy klienta albo zgubiony sprzęt był wart mniej.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>
#include <QMap>
#include <QString>

class QDoubleSpinBox;
class QLineEdit;
class QPushButton;

class OknoObnizki : public QDialog {
    Q_OBJECT

public:
    // najwyzej – kwota z cennika, wyższej wpisać się nie da; domyslna – wpisana na początku
    OknoObnizki(const QString& tytul, const QString& opis, double najwyzej, double domyslna, QWidget* rodzic = nullptr);

    double kwota() const;
    QString powod() const;   // pusty tylko przy kwocie z cennika

    // Dzieli kwotę na sztuki proporcjonalnie do stawek z cennika, co do grosza; reszta z zaokrągleń na ostatniej
    static QMap<QString, double> podziel(const QMap<QString, double>& zCennika, double kwota);

private:
    void sprawdz();

    double m_najwyzej;
    QDoubleSpinBox* m_kwota = nullptr;
    QLineEdit* m_powod = nullptr;
    QPushButton* m_zatwierdz = nullptr;
};
