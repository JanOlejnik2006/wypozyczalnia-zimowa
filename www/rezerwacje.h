// Rezerwacje zalogowanych klientów: nowa i anulowanie. Listę swoich rezerwacji klient ma w /api/konto.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – Rezerwacje : Obsluga;
//   - POLIMORFIZM   – potwierdzenie wysyła przez Poczta&.
//
// Adresy:
//   POST /api/rezerwacje          {"oddzial","od","dni","pozycje":[{"rodzaj","rozmiar"}]} → {"id":"R-100001"}
//   POST /api/rezerwacje/anuluj   {"id"}
//
// Rezerwacje zapisują się po jednej, każda po sprawdzeniu świeżych danych z bazy – dwie osoby naraz
// nie dostaną tej samej ostatniej sztuki.

#pragma once

#include <QObject>
#include <QQueue>
#include <functional>

#include "konta.h"
#include "stany.h"
#include "zapytanie.h"

class Baza;
class Poczta;

class Rezerwacje : public QObject, public Obsluga {
    Q_OBJECT

public:
    Rezerwacje(Baza& baza, Stany& stany, Konta& konta, Poczta& poczta, QObject* rodzic = nullptr);

    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

private:
    void zarezerwuj(const Konta::Sesja& sesja, const Stany::Koszyk& koszyk, const Odpowiadanie& odpowiedz);
    void anuluj(const Konta::Sesja& sesja, const QString& id, const Odpowiadanie& odpowiedz);
    void nastepna();   // z kolejki
    void potwierdz(const QString& email, const QString& id, const Stany::Koszyk& koszyk, const Stany::Wycena& wycena);

    Baza& m_baza;
    Stany& m_stany;
    Konta& m_konta;
    Poczta& m_poczta;
    QQueue<std::function<void()>> m_kolejka;
    bool m_zajete = false;
};
