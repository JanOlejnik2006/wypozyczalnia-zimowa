// Zegar aplikacji – data systemowa z przesunięciem o X dni (symulowany czas),
// żeby na prezentacji pokazać spóźnienia, kary i przeterminowane wypożyczenia.
// W symulacji ruchu może też iść szybciej od prawdziwego (ustawTempo).
// Cały program bierze "dzisiaj" wyłącznie stąd, nigdy z QDate::currentDate().
//
// Wymagania prowadzącego: – (klasa pomocnicza)

#pragma once

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QTimer>

class Zegar : public QObject {
    Q_OBJECT

public:
    explicit Zegar(QObject* rodzic = nullptr);

    QDate dzis() const;              // data systemowa + przesunięcie, a przy innym tempie data symulowana
    QDateTime teraz() const;         // dzis() z bieżącą godziną (do pełnych minut)
    int przesuniecie() const;        // w dniach
    bool symulacja() const;          // inna data albo tempo – do pokazania w pasku stanu

    void przesun(int dni);           // dodaje do przesunięcia (może być ujemne)
    void resetuj();                  // powrót do prawdziwej daty i tempa

    void ustawTempo(int razy);       // ile razy szybciej niż naprawdę; 0 = stoi
    int tempo() const;               // 1 = zwykłe
    void skoczDo(const QDateTime& chwila);   // tylko przy ustawionym tempie, np. przez noc do rana
    void koniecTempa();              // znowu data systemowa + przesunięcie sprzed ustawTempo()

signals:
    void zmieniono();                // inny dzień – GUI odświeża listy i pasek stanu
    void tyknelo();                  // co sekundę, gdy czas jest symulowany

private:
    QDateTime symulowane() const;

    int m_przesuniecie = 0;
    int m_tempo = 1;
    QDateTime m_start;               // prawdziwa chwila, w której symulowany czas wynosił m_od; nieustawione = zwykły zegar
    QDateTime m_od;
    QDate m_dzien;                   // ostatni zgłoszony dzień
    QTimer m_takt;
};
