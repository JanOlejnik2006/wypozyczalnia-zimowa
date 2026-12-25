// Zapytanie przeglądarki, odpowiedź serwera i klasa bazowa części strony.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – Obsluga (obsluz() czysto wirtualna);
//   - DZIEDZICZENIE      – Strony, Stany, Konta, Passkey, Rezerwacje, Mapa : Obsluga;
//   - POLIMORFIZM        – SerwerWww pyta po kolei każdą Obsluga&, nie wiedząc, która odpowie.

#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QUrlQuery>
#include <functional>

struct Zapytanie {
    QByteArray metoda;                        // GET albo POST
    QByteArray sciezka;                       // bez parametrów, np. "/api/stany"
    QUrlQuery parametry;
    QHash<QByteArray, QByteArray> naglowki;   // nazwy małymi literami
    QByteArray tresc;
    QString adres;                            // komputer klienta – do limitów prób
    bool bezpieczne = false;                  // https albo ten sam komputer; tylko wtedy działają konta

    QJsonObject json() const;                 // treść POST
    QByteArray ciastko(const QByteArray& nazwa) const;
};

struct Odpowiedz {
    int kod = 200;
    QByteArray typ = "application/json; charset=utf-8";
    QByteArray tresc;
    QList<QPair<QByteArray, QByteArray>> naglowki;   // dodatkowe, np. Set-Cookie

    static Odpowiedz json(const QJsonObject& tresc);
    static Odpowiedz blad(int kod, const QString& opis);   // {"blad":"…"}
};

using Odpowiadanie = std::function<void(const Odpowiedz& odpowiedz)>;

class Obsluga {
public:
    virtual ~Obsluga() = default;

    // false = to nie jest adres tej części strony; true = odpowiedź już poszła albo pójdzie później
    virtual bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) = 0;
};
