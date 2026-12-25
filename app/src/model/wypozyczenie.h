// Wypożyczenie – jeden klient, kilka sztuk sprzętu, okres w dniach.
//
// Wymagania prowadzącego:
//   - KLASA WEWNĘTRZNA – Wypozyczenie::Pozycja (jedna sztuka sprzętu w wypożyczeniu).
//
// Okres: od dataOd do dataDo (planowany zwrot), liczba dni = dataOd.daysTo(dataDo), co najmniej 1.
// Zwrot po dataDo = spóźnienie. Zwrot częściowy: każda pozycja ma własną datę zwrotu.
// Taryfa godzinowa: liczba godzin i godzina wydania; dataDo = dzień, w którym mija termin.
// Wpłaty i formy płatności: model/platnosc.h.
//
// Pliki (daty jako yyyy-MM-dd, kwoty z kropką):
//   wypozyczenia.txt  id;klient;oddzial;od;do;kaucja;status;taryfa;godzina_od;godziny;pracownik;uwagi
//                     uwagi – np. "rabat 10%: stały klient"; "cofnięte" = pomyłka, wypożyczenia nie było
//                     status: otwarte / zamkniete; taryfa: StrategiaCeny::klucz();
//                     godzina_od (HH:mm) i godziny tylko w taryfie godzinowej
//                     pracownik – login osoby, która wydała sprzęt
//   pozycje.txt       wypozyczenie;uid;cena;data_zwrotu;kara;pracownik;uwagi     data_zwrotu pusta = niezwrócone
//                     uwagi – powód niższej kary albo „wymiana na …”

#pragma once

#include <QDate>
#include <QDateTime>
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
        QString pracownikZwrotu() const;   // login osoby, która przyjęła zwrot
        double kara() const;          // suma kar tej sztuki (spóźnienie, uszkodzenie, zgubienie)

        void ustawCene(double cena);
        QString uwagi() const;        // powód niższej kary, „wymiana na …”; zwykle puste
        bool wymieniona() const;      // oddana w zamian za inną sztukę – cena przeszła na tamtą

        void zwroc(const QDate& data, double kara, const QString& pracownik = {}, const QString& uwagi = {});

    private:
        QString m_uid;
        double m_cena = 0.0;
        QDate m_dataZwrotu;
        double m_kara = 0.0;
        QString m_pracownikZwrotu;
        QString m_uwagi;
    };

    Wypozyczenie() = default;
    Wypozyczenie(const QString& id, const QString& idKlienta, const QString& oddzial,
                 const QDate& dataOd, const QDate& dataDo, double kaucja);

    QString id() const;               // np. "ZAKOPANE-000123"
    QString idKlienta() const;
    QString oddzial() const;
    QDate dataOd() const;
    QDate dataDo() const;             // planowany termin zwrotu
    QDate koniec() const;             // dzień ostatniego zwrotu, ale nie wcześniej niż termin
    int liczbaDni() const;
    QString pracownik() const;        // login osoby, która wydała sprzęt (pusty w starszych danych)
    QString taryfa() const;           // StrategiaCeny::klucz(), domyślnie "dzienna"
    int godziny() const;              // 0 = wypożyczenie na dni
    QTime godzinaOd() const;          // nieważna, gdy na dni
    int okres() const;                // godziny() albo liczbaDni() – jednostka zależy od taryfy
    QDateTime poczatek() const;       // chwila wydania; na dni – początek dnia dataOd
    QDateTime termin() const;         // chwila zwrotu; na dni – początek dnia dataDo
    QString opisOkresu() const;       // "3 dni", "2 godz."
    QString opisTerminu() const;      // "24.12.2026", a na godziny "24.12.2026 14:30"
    double kaucja() const;
    QString uwagi() const;
    bool cofniete() const;            // pomyłka cofnięta zaraz po zapisaniu – raporty takie pomijają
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
    bool przeterminowane(const QDateTime& teraz) const;   // także po godzinie zwrotu tego samego dnia (taryfa godzinowa)
    int dniSpoznienia(const QDate& dzis) const;        // 0, gdy w terminie
    // Rozpoczęte godziny po terminie w dniu zwrotu (0 do 15 min po terminie, przy wypożyczeniu na dni
    // i następnego dnia – wtedy liczy się dniSpoznienia)
    int godzinySpoznienia(const QDateTime& teraz) const;
    QString opisSpoznienia(const QDateTime& teraz) const;   // "3 dni", "2 godz."

    double sumaCen() const;
    double sumaKar() const;

    void przedluz(const QDate& noweDataDo);            // ceny pozycji przelicza Wypozyczalnia
    void ustawPracownika(const QString& login);
    void ustawTaryfe(const QString& taryfa);
    void ustawGodziny(const QTime& godzinaOd, int godziny);   // przelicza też dataDo
    void ustawKaucje(double kaucja);
    void ustawUwagi(const QString& uwagi);
    void oznaczCofniete(const QDate& dzien);           // wszystko oddane za 0 zł, bez kaucji, zamknięte
    void ustawKlienta(const QString& idKlienta);       // po połączeniu dwóch wpisów tej samej osoby
    void zamknij();

private:
    QString m_id;
    QString m_idKlienta;
    QString m_oddzial;
    QDate m_dataOd;
    QDate m_dataDo;
    double m_kaucja = 0.0;
    QString m_pracownik;
    QString m_uwagi;
    QString m_taryfa = "dzienna";
    QTime m_godzinaOd;
    int m_godziny = 0;
    StatusWypozyczenia m_status = StatusWypozyczenia::Otwarte;
    std::vector<Pozycja> m_pozycje;
};
