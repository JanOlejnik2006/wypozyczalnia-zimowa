// Oddział wypożyczalni – informacje dla klientów na stronę WWW: telefon, miejsce na mapie, godziny otwarcia.
// Nazwę i adres oddziału trzyma serwer (tabela oddzialy).
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Oddzial::Godziny (otwarcie i zamknięcie jednego dnia).
//
// Plik oddzialy.txt: id;telefon;szerokosc;dlugosc;godziny
//   np. ZAKOPANE;18 000 00 01;49.2968;19.9488;pn-pt 8:00-18:00, sb-nd 8:00-20:00, 25.12 zamkniete
//   szerokosc i dlugosc – położenie w stopniach (na Mapach Google: prawy przycisk na budynku)
//   dni: pn wt sr cz pt sb nd; dzień, którego nie ma na liście = zamknięte
//   święta: 24.12 8:00-14:00 (co rok) albo 28.03.2027 zamkniete (tylko wtedy) – zamiast godzin z tygodnia
//   telefon, położenie i godziny mogą być puste

#pragma once

#include <QDate>
#include <QMap>
#include <QString>
#include <QTime>
#include <array>

class Oddzial {
public:
    // Klasa wewnętrzna: godziny jednego dnia; nieustawione = zamknięte
    struct Godziny {
        QTime otwarcie;
        QTime zamkniecie;

        bool otwarte() const { return otwarcie.isValid(); }
    };

    Oddzial(const QString& id, const QString& telefon);

    QString id() const;
    QString telefon() const;

    void ustawPolozenie(double szerokosc, double dlugosc);
    bool maPolozenie() const;
    double szerokosc() const;
    double dlugosc() const;

    // "pn-pt 8:00-18:00, sb 9:00-14:00, 25.12 zamkniete"; false = niepoprawny zapis (godziny bez zmian)
    bool ustawGodziny(const QString& tekst);
    QString zapisGodzin() const;                    // tekst podany w ustawGodziny()
    bool maGodziny() const;                         // choć jeden dzień tygodnia otwarty
    Godziny godziny(int dzien) const;               // 1 = poniedziałek … 7 = niedziela (jak QDate::dayOfWeek)
    Godziny godziny(const QDate& dzien) const;      // w tym dniu, ze świętami
    const QMap<QString, Godziny>& swieta() const;   // klucz: "12-25" (co rok) albo "2027-03-28"

private:
    QString m_id;
    QString m_telefon;
    bool m_maPolozenie = false;
    double m_szerokosc = 0.0;
    double m_dlugosc = 0.0;
    QString m_zapisGodzin;
    std::array<Godziny, 7> m_tydzien;      // od poniedziałku
    QMap<QString, Godziny> m_swieta;
};
