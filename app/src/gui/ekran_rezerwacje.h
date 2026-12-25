// Ekran Rezerwacje: co klienci zarezerwowali na stronie WWW albo przez telefon w tym oddziale. Wydanie, odłożenie sztuk,
// zmiana terminu, anulowanie (także kilku naraz), kalendarz wolnego sprzętu i lista do przygotowania na jutro.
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
    QList<Rezerwacja> zaznaczone() const;       // tylko widoczne wiersze
    const Rezerwacja* zaznaczona() const;       // gdy zaznaczona jest dokładnie jedna
    void wydajZaznaczona();
    void anulujZaznaczone();
    void dodajTelefoniczna();
    void zmienZaznaczona();
    void odlozSprzet();
    void poZapisie(const QString& id, const QString& blad, const QString& opis);

    Wypozyczalnia& m_wypozyczalnia;
    SiecOddzialow* m_siec = nullptr;
    QTime m_pobrano;   // kiedy przyszła lista

    QLabel* m_stan = nullptr;
    QLineEdit* m_szukaj = nullptr;
    QTableWidget* m_tabela = nullptr;
    QPushButton* m_nowa = nullptr;
    QPushButton* m_zmien = nullptr;
    QPushButton* m_odloz = nullptr;
    QPushButton* m_anuluj = nullptr;
    QPushButton* m_wydaj = nullptr;
};
