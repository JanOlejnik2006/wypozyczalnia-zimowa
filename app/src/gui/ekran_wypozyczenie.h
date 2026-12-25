// Ekran Wypożyczenie: wybór klienta, skanowanie sprzętu na listę, taryfa i okres,
// wycena na żywo (z rabatem za komplet), zatwierdzenie. Także wydanie rezerwacji ze strony WWW.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – ceny liczy Wypozyczalnia przez StrategiaCeny&, cechy sprzętu opisuje Sprzet::opisCech().
//
// Zeskanowane tagi przychodzą z okna głównego (obsluzTag), tylko gdy ten ekran jest widoczny.

#pragma once

#include <QStringList>
#include <QWidget>
#include <optional>

#include "model/cennik.h"
#include "model/rezerwacja.h"

class PasekPlatnosci;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class SiecOddzialow;
class Wypozyczalnia;

class EkranWypozyczenie : public QWidget {
    Q_OBJECT

public:
    explicit EkranWypozyczenie(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    // Zeskanowany tag: dodaje sztukę do listy albo pokazuje, dlaczego się nie da
    void obsluzTag(const QString& uid);

    void ustawSiec(SiecOddzialow* siec);   // nullptr = serwer wyłączony (bez szukania kont ze strony)
    // Wydanie rezerwacji: klient, taryfa i liczba dni z rezerwacji, sprzęt dochodzi ze skanów
    void zacznijRezerwacje(const Rezerwacja& rezerwacja);

    void pokazKlienta(const QString& id);   // wybiera klienta, np. z ekranu Klienci
    bool pusty() const;                     // nie wybrano klienta ani sprzętu

    void wyczysc();
    void odswiez() { odswiezSprzet(); }   // np. po zmianie cennika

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
    void wybierzEnterem();       // jedyny wynik od razu, przy kilku przejście na listę
    void dodajKlienta();
    void znajdzKonto();          // klient, który założył konto na stronie
    void usunZaznaczone();
    void odswiezSprzet();
    void odswiezWycene();
    void odswiezRezerwacje(const QDate& zwrot);   // co już zeskanowano i czy sprzęt nie jest komuś odłożony
    void odswiezTaryfy();        // lista z cennika; wybrana zostaje, jeśli nadal jest
    void zmienTaryfe();          // dni albo godziny w polu okresu
    QString taryfa() const;      // wybrana z listy, a przy „Najtańszej” ta, w której wychodzi najmniej
    bool naGodziny() const;
    bool sprowadzone() const;
    void zatwierdz();

    // Klasa wewnętrzna: zaczęte wypożyczenie odłożone, bo klient np. jeszcze przymierza buty
    struct Zaczete {
        QString idKlienta;
        QStringList uidy;
        std::optional<Rezerwacja> rezerwacja;
        QString taryfa;
        int okres = 1;
        std::optional<Cennik::Rabat> rabat;
    };
    Zaczete teraz() const;
    void odlozNaChwile();
    void wroc(const Zaczete& zaczete);
    void pokazOdlozone();                 // menu na przycisku
    QString opisZaczetego(const Zaczete& zaczete) const;
    void cofnijOstatnie();                // i z powrotem do formularza, żeby tylko poprawić błąd
    void zmienRabat();
    void dobierz();                       // rozmiar po wzroście i stopie
    Cennik::Rabat rabat() const;          // ręczny, a bez niego stałego klienta

    Wypozyczalnia& m_wypozyczalnia;
    SiecOddzialow* m_siec = nullptr;
    QString m_idKlienta;
    QStringList m_uidy;   // zeskanowane sztuki, w kolejności skanowania
    std::optional<Rezerwacja> m_rezerwacja;   // wydawana teraz
    std::optional<Cennik::Rabat> m_rabatReczny;
    std::vector<Zaczete> m_zaczete;
    Zaczete m_poprzednie;                     // ostatnio zapisane, do cofnięcia

    QLineEdit* m_szukaj = nullptr;
    QListWidget* m_wynikiKlientow = nullptr;
    QLabel* m_wybranyKlient = nullptr;
    QLabel* m_ostrzezenie = nullptr;
    QPushButton* m_konto = nullptr;

    QLabel* m_opisRezerwacji = nullptr;
    QLabel* m_odlozone = nullptr;     // ostrzeżenie: sprzęt potrzebny do rezerwacji
    QTableWidget* m_tabelaSprzetu = nullptr;
    QPushButton* m_usun = nullptr;

    QComboBox* m_taryfa = nullptr;
    QLabel* m_opisOkresu = nullptr;   // „Liczba dni:” / „Liczba godzin:”
    QSpinBox* m_okres = nullptr;      // dni albo godziny
    QDateEdit* m_zwrot = nullptr;     // dzień zwrotu – to samo co liczba dni, tylko z kalendarza
    QLabel* m_termin = nullptr;       // godzina zwrotu w taryfie godzinowej
    QCheckBox* m_sprowadzone = nullptr;   // dopłata za sprzęt z innego oddziału
    QLabel* m_cena = nullptr;
    QLabel* m_komplet = nullptr;
    QLabel* m_kaucja = nullptr;
    QLabel* m_razem = nullptr;
    QLabel* m_podpowiedz = nullptr;   // czego dołożyć, żeby był rabat za komplet
    QPushButton* m_rabat = nullptr;
    PasekPlatnosci* m_platnosc = nullptr;
    QPushButton* m_odloz = nullptr;
    QPushButton* m_odlozoneNaChwile = nullptr;
    QPushButton* m_wypozycz = nullptr;

    QFrame* m_ostatnie = nullptr;     // potwierdzenie ostatniego wypożyczenia, bez okienka blokującego skan
    QLabel* m_opisOstatniego = nullptr;
    QString m_idOstatniego;
    QPushButton* m_cofnij = nullptr;
};
