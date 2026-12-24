// Baza na serwerze Supabase – zapytania REST (PostgREST). Klucz do bazy zna tylko ten program,
// nigdy nie trafia do przeglądarki.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Baza::Wynik.

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <functional>

class QNetworkAccessManager;

class Baza : public QObject {
    Q_OBJECT

public:
    // Klasa wewnętrzna: odpowiedź bazy
    struct Wynik {
        bool ok = false;
        int kod = 0;           // HTTP; 0 = brak połączenia
        QJsonArray wiersze;    // pobrane, dodane, zmienione albo usunięte

        bool powtorzone() const { return kod == 409; }   // taki wiersz już jest
    };
    using Odbior = std::function<void(const Wynik& wynik)>;

    Baza(const QString& adres, const QString& klucz, QObject* rodzic = nullptr);

    void pobierz(const QString& zapytanie, const Odbior& odbior);
    // Supabase oddaje najwyżej 1000 wierszy naraz – pobiera po kolei wszystkie części (zapytanie z order=…)
    void pobierzWszystko(const QString& zapytanie, const Odbior& odbior);
    void dodaj(const QString& tabela, const QJsonObject& wiersz, const Odbior& odbior);
    // Zapytanie musi wskazywać wiersze, np. "konta?id=eq.…"
    void zmien(const QString& zapytanie, const QJsonObject& zmiany, const Odbior& odbior);
    void usun(const QString& zapytanie, const Odbior& odbior);
    void wywolaj(const QString& funkcja, const Odbior& odbior);

    static QString zakodowany(const QString& tekst);   // tekst klienta w adresie zapytania

private:
    void wyslij(const QByteArray& metoda, const QString& zapytanie, const QJsonObject& tresc, const Odbior& odbior);
    void pobierzCzesc(const QString& zapytanie, const QJsonArray& dotad, const Odbior& odbior);

    QString m_adres;
    QString m_klucz;
    QNetworkAccessManager* m_siec = nullptr;
};
