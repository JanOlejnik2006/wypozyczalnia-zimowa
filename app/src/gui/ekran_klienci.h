// Ekran Klienci: wyszukiwanie (nazwisko/telefon), dodawanie, poprawianie i usuwanie klienta, wypożyczenia
// wybranego klienta i ostrzeżenie o przeterminowanych.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.

#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class EkranKlienci : public QWidget {
    Q_OBJECT

public:
    explicit EkranKlienci(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void odswiez();
    void pokazWypozyczenia();
    QString zaznaczonyId() const;
    void dodajKlienta();
    void poprawKlienta();
    void usunKlienta();

    Wypozyczalnia& m_wypozyczalnia;

    QLineEdit* m_szukaj = nullptr;
    QTableWidget* m_klienci = nullptr;
    QLabel* m_wybrany = nullptr;
    QPushButton* m_popraw = nullptr;
    QPushButton* m_usun = nullptr;
    QLabel* m_ostrzezenie = nullptr;
    QTableWidget* m_wypozyczenia = nullptr;
};
