// Logowanie kluczem dostępu (passkey): odciskiem palca, twarzą albo PIN-em telefonu lub komputera, bez hasła.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE    – Passkey : Obsluga;
//   - KLASA WEWNĘTRZNA – Passkey::Wyzwanie.
//
// Adresy (pod /api/passkey):
//   GET  /api/passkey                      {"dostepne":…, "klucze":[…]} – klucze zalogowanego klienta
//   POST /api/passkey/wyzwanie, zaloguj    logowanie; klient nie podaje nawet adresu e-mail
//   POST /api/passkey/dodaj, zapisz, usun  tylko zalogowany, a „dodaj” wymaga też hasła
//
// Klucze są w tabeli klucze_dostepu (db/aktualizacja-1.8.0.sql). Bez niej przycisków na stronie nie ma.

#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>

#include "podpis.h"
#include "zapytanie.h"

class Baza;
class Konta;
class Poczta;

class Passkey : public QObject, public Obsluga {
    Q_OBJECT

public:
    static constexpr int MAKS_KLUCZY = 10;   // na jednym koncie

    Passkey(Baza& baza, Konta& konta, Poczta& poczta, const QString& adresStrony, QObject* rodzic = nullptr);

    void sprawdzBaze();   // czy jest tabela na klucze
    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

private:
    // Klasa wewnętrzna: wylosowany ciąg do podpisania; działa raz i przez 5 minut
    struct Wyzwanie {
        QString idKonta;   // puste = logowanie
        QDateTime wygasa;
    };

    void podaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void dodaj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void zapisz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void usun(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);
    void zaloguj(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz);

    QByteArray noweWyzwanie(const QString& idKonta);
    bool zuzyjWyzwanie(const QByteArray& numer, const QString& idKonta);   // true = było ważne i dla tego konta

    Baza& m_baza;
    Konta& m_konta;
    Poczta& m_poczta;
    Podpis m_podpis;
    bool m_jestTabela = false;
    QHash<QByteArray, Wyzwanie> m_wyzwania;
};
