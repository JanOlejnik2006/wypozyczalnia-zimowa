// Wiadomości e-mail do klientów: potwierdzenie konta i rezerwacji, nowe hasło.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – Poczta;
//   - DZIEDZICZENIE      – PocztaSmtp, PocztaPlik : Poczta;
//   - POLIMORFIZM        – Konta i Rezerwacje wysyłają przez Poczta&, nie wiedząc, dokąd trafi wiadomość;
//   - ZAPIS DO PLIKU     – PocztaPlik.

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class Poczta {
public:
    virtual ~Poczta() = default;

    virtual bool wysyla() const = 0;   // false = wiadomości nie dochodzą do klientów (wersja pokazowa)
    virtual void wyslij(const QString& adres, const QString& temat, const QString& tresc) = 0;
};

// Bez skrzynki w config.txt: wiadomości dopisują się do pliku
class PocztaPlik : public Poczta {
public:
    explicit PocztaPlik(const QString& plik);

    bool wysyla() const override;
    void wyslij(const QString& adres, const QString& temat, const QString& tresc) override;

private:
    QString m_plik;
};

// Skrzynka u dostawcy poczty (SMTP, port 465 – połączenie od początku szyfrowane)
class PocztaSmtp : public QObject, public Poczta {
    Q_OBJECT

public:
    // nadawca – adres, z którego idą wiadomości; nazwa – podpis przy nim
    PocztaSmtp(const QString& serwer, quint16 port, const QString& login, const QString& haslo,
               const QString& nadawca, const QString& nazwa, QObject* rodzic = nullptr);

    bool wysyla() const override;
    void wyslij(const QString& adres, const QString& temat, const QString& tresc) override;

private:
    QString m_serwer;
    quint16 m_port;
    QString m_login;
    QString m_haslo;
    QString m_nadawca;
    QString m_nazwa;
};
