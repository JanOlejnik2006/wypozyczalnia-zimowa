// Dane innych oddziałów i strony WWW z serwera Supabase – tylko online.
//
// Wymagania prowadzącego: – (dodatek po MVP)
//
// Co robi:
//   - pobierzZmiany(): sprzęt oddziału i zwroty przyjęte gdzie indziej → Wypozyczalnia::zastosujZSerwera();
//     woła ją sygnał SerwerSupabase::zsynchronizowano (kolejka pusta, serwer odpowiada);
//   - znajdzWypozyczenie(): otwarte wypożyczenie zeskanowanej sztuki, zrobione w innym oddziale;
//   - pobierzDostepne(), pobierzZamowienia(): ekran Inne oddziały;
//   - pobierzRezerwacje(), szukajKont(): rezerwacje i konta klientów ze strony WWW.
// Zmiany zapisuje Wypozyczalnia, a na serwer wysyła je KolejkaSync + SerwerSupabase. Wyjątek: rezerwacje (dodanie,
// zmiana, anulowanie) idą od razu, bo klient może w tej samej chwili zmieniać je na stronie.

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <functional>
#include <memory>
#include <vector>

#include "model/klient.h"
#include "model/rezerwacja.h"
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

    // Rezerwacje ze strony WWW, które czekają w tym oddziale na odbiór – od najbliższej
    using WynikRezerwacji = std::function<void(const QList<Rezerwacja>& rezerwacje, const QString& blad)>;
    void pobierzRezerwacje(QObject* kontekst, const WynikRezerwacji& wynik);
    // Jedna albo kilka naraz; anulowane – które naprawdę (resztę ktoś mógł przed chwilą wydać albo anulować)
    using WynikAnulowania = std::function<void(const QStringList& anulowane, const QString& blad)>;
    void anulujRezerwacje(const QStringList& id, QObject* kontekst, const WynikAnulowania& wynik);
    // Klient zadzwonił: nowa rezerwacja bez konta albo inny termin, godzina i sprzęt w tej, która czeka.
    // Cena według obecnego cennika. id – numer zapisanej rezerwacji
    using WynikZapisu = std::function<void(const QString& id, const QString& blad)>;
    void dodajRezerwacje(const Rezerwacja::Dane& dane, QObject* kontekst, const WynikZapisu& wynik);
    void zmienRezerwacje(const Rezerwacja& stara, const Rezerwacja::Dane& dane, QObject* kontekst, const WynikZapisu& wynik);
    // Potwierdzone konta ze strony po początku nazwiska; Klient bez ID, z kontem
    using WynikKont = std::function<void(const std::vector<Klient>& konta, const QString& blad)>;
    void szukajKont(const QString& nazwisko, QObject* kontekst, const WynikKont& wynik);

signals:
    void zmieniono(const QStringList& opisy);   // inny oddział zmienił coś, co nas dotyczy

private:
    // GET adres/rest/v1/<sciezka>; wynik(false, {}, blad) przy braku sieci albo odmowie serwera
    using WynikPobrania = std::function<void(bool ok, const QJsonArray& wiersze, const QString& blad)>;
    void pobierz(const QString& sciezka, QObject* kontekst, const WynikPobrania& wynik);
    // Supabase oddaje najwyżej 1000 wierszy naraz, więc długie listy idą częściami. Sciezka musi mieć order
    // po niepowtarzalnych kolumnach – inaczej na granicy części wiersz mógłby zginąć albo się powtórzyć.
    void pobierzWszystko(const QString& sciezka, QObject* kontekst, const WynikPobrania& wynik, const QJsonArray& dotad = {});
    // PATCH – zmienia wskazane wiersze i oddaje je po zmianie
    void zmien(const QString& sciezka, const QJsonObject& zmiany, QObject* kontekst, const WynikPobrania& wynik);
    QJsonObject wierszRezerwacji(const Rezerwacja::Dane& dane) const;   // termin, sprzęt i cena
    void wyslij(const QByteArray& metoda, const QString& sciezka, const QByteArray& tresc, QObject* kontekst,
                const WynikPobrania& wynik);

    QString m_adres;
    QString m_klucz;
    Wypozyczalnia& m_wypozyczalnia;
    KolejkaSync& m_kolejka;
    QNetworkAccessManager* m_siec = nullptr;
    bool m_pobieranie = false;
    int m_wersjaKolejki = 0;   // rośnie przy każdej zmianie kolejki – dane pobrane wcześniej są nieaktualne
};
