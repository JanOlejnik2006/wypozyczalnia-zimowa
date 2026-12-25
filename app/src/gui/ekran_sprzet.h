// Ekran Sprzęt: tabela całego sprzętu oddziału, zmiana stanu (np. serwis), dodawanie i poprawianie sztuk, karta z historią.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – tabela pokazuje każdy rodzaj sprzętu przez Sprzet* (typ(), opisCech()),
//                   nowa sztuka powstaje przez Sprzet::utworz() i sama odczytuje swoje cechy.
//
// Skan znanego tagu zaznacza sztukę w tabeli; skan nieznanego otwiera dodawanie z wpisanym UID.

#pragma once

#include <QSet>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class Wypozyczalnia;

class EkranSprzet : public QWidget {
    Q_OBJECT

public:
    explicit EkranSprzet(Wypozyczalnia& wypozyczalnia, QWidget* rodzic = nullptr);

    void obsluzTag(const QString& uid);
    void odswiez();

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void zaznacz(const QString& uid);
    QString zaznaczonyUid() const;
    void zmienStan();
    void oddajRoznice(const QString& uid);   // po naprawie, gdy klient zapłacił za uszkodzenie
    void dodajSprzet(const QString& uid = QString());
    void poprawSprzet();
    void pokazKarte();   // dane i historia sztuki
    void otworzSerwis();

    Wypozyczalnia& m_wypozyczalnia;

    QLineEdit* m_szukaj = nullptr;
    QComboBox* m_filtrStanu = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_podsumowanie = nullptr;
    QSet<QString> m_spisane;   // zeskanowane w inwentaryzacji
    QPushButton* m_serwis = nullptr;
    QPushButton* m_karta = nullptr;
    QPushButton* m_zmienStan = nullptr;
    QPushButton* m_popraw = nullptr;
};
