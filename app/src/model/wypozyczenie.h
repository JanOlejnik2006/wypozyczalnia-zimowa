// Wypożyczenie – jeden klient, kilka sztuk sprzętu, okres w dniach.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Wypozyczenie::Pozycja (jedna sztuka sprzętu w wypożyczeniu).
//
// Okres: od dataOd do dataDo (planowany zwrot), liczba dni = dataOd.daysTo(dataDo), co najmniej 1.
// Zwrot po dataDo = spóźnienie. Zwrot częściowy: każda pozycja ma własną datę zwrotu.
// Płatność = tylko kwota (bez formy płatności).
//
// Pliki (daty jako yyyy-MM-dd, kwoty z kropką):
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status      status: otwarte / zamkniete
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara     data_zwrotu pusta = niezwrócone

#pragma once

#include <QDate>
#include <QString>
#include <vector>

enum class StatusWypozyczenia {
    Otwarte,
    Zamkniete,   // wszystkie pozycje zwrócone (lub zgubione) i rozliczone
};

QString statusNaTekst(StatusWypozyczenia status);                   // "otwarte" / "zamkniete"
bool statusZTekstu(const QString& tekst, StatusWypozyczenia& status);

class Wypozyczenie {
public:
    // Klasa wewnętrzna: jedna sztuka sprzętu w wypożyczeniu
    class Pozycja {
    public:
        Pozycja(const QString& uid, double cena);

        QString uid() const;
        double cena() const;          // cena za cały okres, liczona przy wypożyczeniu/przedłużeniu
        bool zwrocona() const;        // dataZwrotu().isValid()
        QDate dataZwrotu() const;     // pusta (nieważna) = jeszcze nie zwrócona
        double kara() const;          // suma kar tej sztuki (spóźnienie, uszkodzenie, zgubienie)

        void ustawCene(double cena);
        void zwroc(const QDate& data, double kara);

    private:
        QString m_uid;
        double m_cena = 0.0;
        QDate m_dataZwrotu;
        double m_kara = 0.0;
    };

    Wypozyczenie() = default;
    Wypozyczenie(const QString& id, const QString& idKlienta, const QString& oddzial,
                 const QDate& dataOd, const QDate& dataDo, double kaucja);

    QString id() const;               // np. "ZAKOPANE-000123"
    QString idKlienta() const;
    QString oddzial() const;
    QDate dataOd() const;
    QDate dataDo() const;             // planowany termin zwrotu
    int liczbaDni() const;
    double kaucja() const;
    StatusWypozyczenia status() const;
    bool otwarte() const;

    std::vector<Pozycja>& pozycje();
    const std::vector<Pozycja>& pozycje() const;
    void dodajPozycje(const Pozycja& pozycja);
    Pozycja* pozycja(const QString& uid);              // nullptr, gdy tej sztuki tu nie ma
    const Pozycja* pozycja(const QString& uid) const;

    bool wszystkoZwrocone() const;
    int liczbaNiezwroconych() const;

    // Przeterminowane = otwarte, dzis > dataDo i jest choć jedna niezwrócona sztuka
    bool przeterminowane(const QDate& dzis) const;
    int dniSpoznienia(const QDate& dzis) const;        // 0, gdy w terminie

    double sumaCen() const;
    double sumaKar() const;

    void przedluz(const QDate& noweDataDo);            // ceny pozycji przelicza Wypozyczalnia
    void ustawKaucje(double kaucja);
    void zamknij();

private:
    QString m_id;
    QString m_idKlienta;
    QString m_oddzial;
    QDate m_dataOd;
    QDate m_dataDo;
    double m_kaucja = 0.0;
    StatusWypozyczenia m_status = StatusWypozyczenia::Otwarte;
    std::vector<Pozycja> m_pozycje;
};
