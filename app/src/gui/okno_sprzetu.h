// Okno sprzętu: UID naklejki (skan albo wpisany), typ, nazwa i cechy – nowa sztuka albo poprawka.
// Przy poprawianiu zeskanowanie innej naklejki oznacza wymianę zniszczonej.
// Seria: po wpisaniu danych każdy skan od razu dodaje kolejną taką samą sztukę.
//
// Wymagania prowadzącego:
//   - PREZENTACJA DANYCH Z UŻYCIEM BIBLIOTEKI GRAFICZNEJ – Qt Widgets;
//   - DZIEDZICZENIE i POLIMORFIZM – OknoSprzetu : QDialog, OdbiorcaSkanu.

#pragma once

#include <QDialog>
#include <QStringList>

#include "gui/odbiorca_skanu.h"

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QLabel;
class QLineEdit;
class Wypozyczalnia;

class OknoSprzetu : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    // uid – znana sztuka = poprawianie; nieznany = zeskanowana naklejka nowej; pusty = jeszcze nie zeskanowano
    OknoSprzetu(Wypozyczalnia& wypozyczalnia, const QString& uid, QWidget* rodzic = nullptr);

    QString uid() const;
    QStringList dodane() const;   // UID nowych sztuk; w serii kilka, także gdy okno potem zamknięto
    bool przyjmijSkan(const QString& uid) override;

private:
    void odswiezPola();      // długość albo rozmiar, DIN tylko przy nartach
    QString cechy() const;   // jak w sprzet.txt, np. "dlugosc=170,din=8"
    bool dodajAlboPopraw(QString* blad);
    void zapisz();           // okno zostaje otwarte, dopóki dane są błędne

    Wypozyczalnia& m_wypozyczalnia;
    QString m_poprawiany;    // UID poprawianej sztuki; pusty = nowa
    QStringList m_dodane;
    QLineEdit* m_uid = nullptr;
    QComboBox* m_typ = nullptr;
    QLineEdit* m_nazwa = nullptr;
    QLabel* m_opisRozmiaru = nullptr;
    QLineEdit* m_rozmiar = nullptr;
    QLabel* m_opisDin = nullptr;
    QLineEdit* m_din = nullptr;
    QCheckBox* m_seria = nullptr;
    QLabel* m_wynik = nullptr;   // co dodano w serii albo dlaczego się nie udało
    QDialogButtonBox* m_przyciski = nullptr;
};
