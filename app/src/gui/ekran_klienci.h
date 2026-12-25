// Ekran Klienci: wyszukiwanie (nazwisko/telefon), dodawanie, poprawianie i usuwanie klienta, wypożyczenia
// wybranego klienta i ostrzeżenie o przeterminowanych. Pokazuje pierwszych MAKS_WIERSZY, resztę znajduje wyszukiwanie.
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

    void odswiez();

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna
    void otworz(const QString& idWypozyczenia);        // dwuklik na wypożyczeniu
    void wypozycz(const QString& idKlienta);

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void pokazWypozyczenia();
    QString zaznaczonyId() const;
    void dodajKlienta();
    void poprawKlienta();
    void usunKlienta();
    void polacz();   // dwa wpisy tej samej osoby w jeden

    static constexpr int MAKS_WIERSZY = 200;

    Wypozyczalnia& m_wypozyczalnia;

    QLineEdit* m_szukaj = nullptr;
    QTableWidget* m_klienci = nullptr;
    QLabel* m_wiecej = nullptr;   // ilu klientów nie widać na liście
    QLabel* m_wybrany = nullptr;
    QPushButton* m_wypozycz = nullptr;
    QPushButton* m_popraw = nullptr;
    QPushButton* m_usun = nullptr;
    QPushButton* m_wplaty = nullptr;
    QPushButton* m_polacz = nullptr;
    QLabel* m_ostrzezenie = nullptr;
    QTableWidget* m_wypozyczenia = nullptr;
};
