// Ekran Rezerwacje: co klienci zarezerwowali na stronie WWW w tym oddziale, wydanie sprzętu, anulowanie.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets.
//
// „Wydaj sprzęt” przechodzi na ekran Wypożyczenie z gotowym klientem, taryfą i liczbą dni; tam skanuje się sztuki.
// Lista jest prosto z serwera. Pobiera się też, gdy ekran jest schowany: korzystają z niej ostrzeżenia
// przy wypożyczaniu i liczba dzisiejszych odbiorów na zakładce.

#pragma once

#include <QTime>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Rezerwacja;
class SiecOddzialow;
class Wypozyczalnia;

class EkranRezerwacje : public QWidget {
    Q_OBJECT

public:
    explicit EkranRezerwacje(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void ustawSiec(SiecOddzialow* siec);   // nullptr = serwer wyłączony
    void pobierz();

signals:
    void wydaj(const Rezerwacja& rezerwacja);
    void naDzis(int ile);                              // ile rezerwacji czeka na odbiór dzisiaj
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void pokaz();
    void filtruj();   // wiersze pasujące do pola „Szukaj”
    void odswiezPrzyciski();
    const Rezerwacja* zaznaczona() const;
    void wydajZaznaczona();
    void anulujZaznaczona();

    Wypozyczalnia& m_wypozyczalnia;
    SiecOddzialow* m_siec = nullptr;
    QTime m_pobrano;   // kiedy przyszła lista

    QLabel* m_stan = nullptr;
    QLineEdit* m_szukaj = nullptr;
    QTableWidget* m_tabela = nullptr;
    QPushButton* m_anuluj = nullptr;
    QPushButton* m_wydaj = nullptr;
};
