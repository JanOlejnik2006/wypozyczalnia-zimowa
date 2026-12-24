// Dane innych oddziałów z serwera Supabase – tylko odczyt i tylko online.
//
// Wymagania prowadzącego: – (dodatek po MVP)
//
// Co robi:
//   - pobierzZmiany(): sprzęt oddziału i zwroty przyjęte gdzie indziej → Wypozyczalnia::zastosujZSerwera();
//     woła ją sygnał SerwerSupabase::zsynchronizowano (kolejka pusta, serwer odpowiada);
//   - znajdzWypozyczenie(): otwarte wypożyczenie zeskanowanej sztuki, zrobione w innym oddziale;
//   - pobierzDostepne(), pobierzZamowienia(): ekran Inne oddziały.
// Zmiany zapisuje Wypozyczalnia, a na serwer wysyła je KolejkaSync + SerwerSupabase.

#pragma once

#include <QJsonArray>
#include <QObject>
#include <QStringList>
#include <functional>
#include <memory>
#include <vector>

#include "model/sprzet.h"
#include "model/zamowienie.h"

class KolejkaSync;
class ObceWypozyczenie;
class QNetworkAccessManager;
class Wypozyczalnia;

class SiecOddzialow : public QObject {
    Q_OBJECT

public:
    SiecOddzialow(const QString& adres, const QString& klucz, Wypozyczalnia& wypozyczalnia, KolejkaSync& kolejka,
                  QObject* rodzic = nullptr);

    void pobierzZmiany();

    // Wynik: wypożyczenie; nullptr i pusty blad = nikt tej sztuki nie wypożyczył; nullptr i blad = nie da się sprawdzić.
    // Gdy kontekst zniknie przed odpowiedzią, wynik nie jest wołany.
    using WynikSzukania = std::function<void(std::unique_ptr<ObceWypozyczenie> wypozyczenie, const QString& blad)>;
    void znajdzWypozyczenie(const QString& uid, QObject* kontekst, const WynikSzukania& wynik);

    // Dostępny sprzęt w innych oddziałach, bez sztuk z otwartym zamówieniem; blad niepusty = nie udało się
    using WynikDostepnych = std::function<void(std::vector<std::unique_ptr<Sprzet>> sprzet, const QString& blad)>;
    void pobierzDostepne(QObject* kontekst, const WynikDostepnych& wynik);
    // Ostatnie zamówienia do nas i od nas, najnowsze pierwsze
    using WynikZamowien = std::function<void(std::vector<Zamowienie> zamowienia, const QString& blad)>;
    void pobierzZamowienia(QObject* kontekst, const WynikZamowien& wynik);

signals:
    void zmieniono(const QStringList& opisy);   // inny oddział zmienił coś, co nas dotyczy

private:
    // GET adres/rest/v1/<sciezka>; wynik(false, {}, blad) przy braku sieci albo odmowie serwera
    using WynikPobrania = std::function<void(bool ok, const QJsonArray& wiersze, const QString& blad)>;
    void pobierz(const QString& sciezka, QObject* kontekst, const WynikPobrania& wynik);

    QString m_adres;
    QString m_klucz;
    Wypozyczalnia& m_wypozyczalnia;
    KolejkaSync& m_kolejka;
    QNetworkAccessManager* m_siec = nullptr;
    bool m_pobieranie = false;
    int m_wersjaKolejki = 0;   // rośnie przy każdej zmianie kolejki – dane pobrane wcześniej są nieaktualne
};
