// Ekran Wypożyczenie: wybór klienta, skanowanie sprzętu na listę, taryfa i okres,
// wycena na żywo (z rabatem za komplet), zatwierdzenie.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – ceny liczy Wypozyczalnia przez StrategiaCeny&, cechy sprzętu opisuje Sprzet::opisCech().
//
// Zeskanowane tagi przychodzą z okna głównego (obsluzTag), tylko gdy ten ekran jest widoczny.

#pragma once

#include <QStringList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class Wypozyczalnia;

class EkranWypozyczenie : public QWidget {
    Q_OBJECT

public:
    explicit EkranWypozyczenie(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    // Zeskanowany tag: dodaje sztukę do listy albo pokazuje, dlaczego się nie da
    void obsluzTag(const QString& uid);

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;    // odświeżenie list (dane mogły się zmienić)

private:
    QWidget* zbudujKlienta();
    QWidget* zbudujSprzet();
    QWidget* zbudujPodsumowanie();

    void szukajKlientow();
    void wybierzKlienta();
    void dodajKlienta();
    void usunZaznaczone();
    void odswiezSprzet();
    void odswiezWycene();
    void odswiezTaryfy();        // lista z cennika; wybrana zostaje, jeśli nadal jest
    void zmienTaryfe();          // dni albo godziny w polu okresu
    QString taryfa() const;
    void zatwierdz();
    void wyczysc();

    Wypozyczalnia& m_wypozyczalnia;
    QString m_idKlienta;
    QStringList m_uidy;   // zeskanowane sztuki, w kolejności skanowania

    QLineEdit* m_szukaj = nullptr;
    QListWidget* m_wynikiKlientow = nullptr;
    QLabel* m_wybranyKlient = nullptr;
    QLabel* m_ostrzezenie = nullptr;

    QTableWidget* m_tabelaSprzetu = nullptr;
    QPushButton* m_usun = nullptr;

    QComboBox* m_taryfa = nullptr;
    QLabel* m_opisOkresu = nullptr;   // „Liczba dni:” / „Liczba godzin:”
    QSpinBox* m_okres = nullptr;      // dni albo godziny
    QLabel* m_termin = nullptr;
    QLabel* m_cena = nullptr;
    QLabel* m_komplet = nullptr;
    QLabel* m_kaucja = nullptr;
    QLabel* m_razem = nullptr;
    QPushButton* m_wypozycz = nullptr;
};
