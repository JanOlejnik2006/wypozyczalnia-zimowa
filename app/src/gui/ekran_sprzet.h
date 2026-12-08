// Ekran Sprzęt: tabela całego sprzętu oddziału, zmiana stanu (np. serwis), dodawanie nowej sztuki.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - POLIMORFIZM – tabela pokazuje każdy rodzaj sprzętu przez Sprzet* (typ(), opisCech()),
//                   nowa sztuka powstaje przez Sprzet::utworz() i sama odczytuje swoje cechy.
//
// Skan znanego tagu zaznacza sztukę w tabeli; skan nieznanego otwiera dodawanie z wpisanym UID.

#pragma once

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

signals:
    void komunikat(const QString& tekst, bool blad);   // do paska stanu okna

protected:
    void showEvent(QShowEvent* zdarzenie) override;

private:
    void odswiez();
    void zaznacz(const QString& uid);
    QString zaznaczonyUid() const;
    void zmienStan();
    void dodajSprzet(const QString& uid = QString());

    Wypozyczalnia& m_wypozyczalnia;

    QLineEdit* m_szukaj = nullptr;
    QComboBox* m_filtrStanu = nullptr;
    QTableWidget* m_tabela = nullptr;
    QLabel* m_podsumowanie = nullptr;
    QPushButton* m_zmienStan = nullptr;
};
