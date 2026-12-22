// Zamówienie sprzętu z innego oddziału. Przebieg: nowe → wysłane → dostarczone (albo anulowane, póki nowe).
//
// Wymagania prowadzącego: – (zwykła klasa modelu danych)
//
// Zamówienia są tylko na serwerze (tabela zamowienia) – dotyczą dwóch oddziałów naraz.

#pragma once

#include <QJsonObject>
#include <QString>

enum class StatusZamowienia {
    Nowe,
    Wyslane,
    Dostarczone,
    Anulowane,
};

QString statusNaTekst(StatusZamowienia status);           // "nowe", "wyslane", "dostarczone", "anulowane"
QString statusDoWyswietlenia(StatusZamowienia status);    // "wysłane"
bool statusZTekstu(const QString& tekst, StatusZamowienia& status);

class Zamowienie {
public:
    Zamowienie() = default;
    Zamowienie(const QString& id, const QString& uid, const QString& zOddzialu, const QString& doOddzialu,
               double doplata);

    // Wiersz tabeli zamowienia z dołączonym sprzętem (select=*,sprzet(*)); false = niepełne dane
    static bool zJson(const QJsonObject& wiersz, Zamowienie& wynik);
    QJsonObject wiersz() const;          // do wysłania na serwer

    QString id() const;                  // "ZAKOPANE-Z-1765290000123"
    QString uid() const;
    QString zOddzialu() const;           // skąd
    QString doOddzialu() const;          // dokąd (ten oddział zamówił)
    double doplata() const;
    StatusZamowienia status() const;
    QJsonObject sprzet() const;          // wiersz tabeli sprzet; pusty dla dopiero utworzonego

    void ustawStatus(StatusZamowienia status);

private:
    QString m_id;
    QString m_uid;
    QString m_zOddzialu;
    QString m_doOddzialu;
    double m_doplata = 0.0;
    StatusZamowienia m_status = StatusZamowienia::Nowe;
    QJsonObject m_sprzet;
};
