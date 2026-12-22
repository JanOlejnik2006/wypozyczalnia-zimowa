// Zegar aplikacji – data systemowa z przesunięciem o X dni (symulowany czas),
// żeby na prezentacji pokazać spóźnienia, kary i przeterminowane wypożyczenia.
// Cały program bierze "dzisiaj" wyłącznie stąd, nigdy z QDate::currentDate().
//
// Wymagania prowadzącego: – (klasa pomocnicza)

#pragma once

#include <QDate>
#include <QDateTime>
#include <QObject>

class Zegar : public QObject {
    Q_OBJECT

public:
    explicit Zegar(QObject* rodzic = nullptr);

    QDate dzis() const;              // QDate::currentDate() + przesunięcie
    QDateTime teraz() const;         // dzis() z bieżącą godziną (do pełnych minut)
    int przesuniecie() const;        // w dniach
    bool symulacja() const;          // przesunięcie != 0 – do pokazania w pasku stanu

    void przesun(int dni);           // dodaje do przesunięcia (może być ujemne)
    void resetuj();                  // powrót do prawdziwej daty

signals:
    void zmieniono();                // GUI odświeża listy i pasek stanu

private:
    int m_przesuniecie = 0;
};
