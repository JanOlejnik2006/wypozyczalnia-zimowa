// Lista do serwisu: uszkodzony sprzęt z opisem usterki oraz narty i snowboardy, którym po kilku wypożyczeniach należy się
// ostrzenie i smarowanie (co ile – w cenniku, zakładka Zasady).
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QDialog>

class QLabel;
class QTableWidget;
class Wypozyczalnia;

class OknoSerwisu : public QDialog {
    Q_OBJECT

public:
    explicit OknoSerwisu(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

signals:
    void naprawiono(const QString& uid);   // sztuka jest znowu dostępna; ekran może zapytać o zwrot różnicy klientowi

private:
    void pokaz();
    QString zaznaczona(const QTableWidget* tabela) const;
    void opisz();
    void napraw();
    void przeglad();

    Wypozyczalnia& m_wypozyczalnia;
    QLabel* m_opis = nullptr;
    QTableWidget* m_usterki = nullptr;
    QTableWidget* m_przeglady = nullptr;
};
