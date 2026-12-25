// Inwentaryzacja: skanuje się wszystko, co stoi na regałach, a program pokazuje, czego brakuje i co się nie zgadza.
// Okienko można zamknąć i wrócić – zeskanowane sztuki pamięta ekran Sprzęt do końca pracy programu.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE I POLIMORFIZM – OdbiorcaSkanu;
//   - RAPORT Z DZIAŁANIA PROGRAMU DO PLIKU TEKSTOWEGO – „Zapisz wynik”.

#pragma once

#include <QDialog>
#include <QSet>

#include "gui/odbiorca_skanu.h"

class QLabel;
class QTableWidget;
class Sprzet;
class Wypozyczalnia;

class OknoInwentaryzacji : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    OknoInwentaryzacji(Wypozyczalnia& wypozyczalnia, QSet<QString>& spisane, QWidget* rodzic = nullptr);

    bool przyjmijSkan(const QString& uid) override;
    QStringList brakujace() const;   // UID sztuk, które powinny być na miejscu, a nie zostały zeskanowane
    QString raport() const;

private:
    bool powinnaByc(const Sprzet& sztuka) const;
    QString niezgodnosc(const QString& uid) const;   // pusta = wszystko się zgadza
    void pokaz();
    void zapisz();
    void oznaczZgubione();

    Wypozyczalnia& m_wypozyczalnia;
    QSet<QString>& m_spisane;
    QLabel* m_licznik = nullptr;
    QLabel* m_ostatni = nullptr;
    QTableWidget* m_braki = nullptr;
    QTableWidget* m_niezgodne = nullptr;
};
