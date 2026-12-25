// Wypożyczalnia – logika jednego oddziału: sprzęt, klienci, wypożyczenia, zwroty, kary.
// GUI woła tylko tę klasę; ta trzyma dane w pamięci i po każdej zmianie zapisuje je przez Repozytorium.
//
// Wymagania prowadzącego:
//   - POLIMORFIZM        – korzysta z Repozytorium&, StrategiaCeny i Sprzet przez klasy bazowe;
//   - KLASY WEWNĘTRZNE   – Wypozyczalnia::Wycena, Wypozyczalnia::WynikZwrotu, Wypozyczalnia::Operacja.
//
// Ustalenia MVP:
//   - klient z przeterminowanym wypożyczeniem – tylko ostrzeżenie (maPrzeterminowane), nie blokada;
//   - okres = liczba dni (co najmniej 1), a w taryfie godzinowej liczba godzin (1–24);
//   - komplet (np. narty + buty + kask) – rabat na cenę jego sztuk, kaucja bez zmian;
//   - nieznany tag = komunikat w blad; nowy sprzęt dodaje się osobno (dodajSprzet);
//   - "dzisiaj" zawsze z Zegar (symulowany czas).
//
// Inne oddziały (tylko online): zwrot sprzętu wypożyczonego gdzie indziej, zamówienia i zmiany z serwera –
// wypozyczalnia_siec.cpp, dane dostarcza SiecOddzialow. Rezerwacje i konta ze strony WWW –
// wypozyczalnia_rezerwacje.cpp, też przez SiecOddzialow. Poprawianie i usuwanie danych – wypozyczalnia_poprawki.cpp.
// Płatności, cofanie pomyłek, rabaty i podpowiedzi przy ladzie – wypozyczalnia_lada.cpp.
//
// Synchronizacja: po ustawKolejke() każda udana zmiana trafia też do KolejkaSync (wysyła ją SerwerSupabase).
//
// Metody zmieniające dane: true = udało się i zapisano; false = nic nie zmieniono, opis w blad.

#pragma once

#include <QDate>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <memory>
#include <optional>
#include <vector>

#include "model/cennik.h"
#include "model/klient.h"
#include "model/platnosc.h"
#include "model/rezerwacja.h"
#include "model/sprzet.h"
#include "model/wypozyczenie.h"
#include "model/zamowienie.h"

class KolejkaSync;
class ObceWypozyczenie;
class QJsonArray;
class QJsonObject;
class Repozytorium;
class StrategiaCeny;
class Zaplecze;
class Zegar;

class Wypozyczalnia {
public:
    // Klasa wewnętrzna: podsumowanie przed zatwierdzeniem wypożyczenia
    struct Wycena {
        double cena = 0.0;      // suma cen wszystkich sztuk za cały okres (po rabacie)
        double rabat = 0.0;     // ile taniej dzięki kompletom
        QStringList komplety;   // nazwy naliczonych kompletów
        QMap<QString, double> ceny;   // UID → cena sztuki po rabacie
        double rabatDodatkowy = 0.0;  // ręczny albo stałego klienta; też już odjęty od cen
        double doplata = 0.0;   // za sprowadzenie sprzętu z innego oddziału; jest już w cenie
        double kaucja = 0.0;
        double razem = 0.0;     // cena + kaucja – do zapłaty przy wypożyczeniu
    };

    // Klasa wewnętrzna: wynik zwrotu (lub zgłoszenia zgubienia) jednej sztuki
    struct WynikZwrotu {
        QString idWypozyczenia;
        int dniSpoznienia = 0;
        int godzinySpoznienia = 0;      // tylko taryfa godzinowa, w dniu zwrotu
        double karaSpoznienie = 0.0;    // za dni albo za przekroczone godziny
        double karaUszkodzenie = 0.0;   // albo za zgubienie
        double doplataOddzial = 0.0;    // za zwrot w innym oddziale niż wypożyczenie
        double kara = 0.0;              // suma kar i dopłat tej sztuki
        bool wszystkoZwrocone = false;  // to była ostatnia sztuka – wypożyczenie zamknięte
        double rozliczenie = 0.0;       // gdy wszystkoZwrocone: kaucja − suma kar
                                        // (> 0 zwrot dla klienta, < 0 dopłata klienta)
    };

    // Klasa wewnętrzna: zmiany zrobione, dopóki ten obiekt istnieje, cofają się razem (cofnij()). Np. zwrot
    // trzech sztuk i oddanie kaucji to jedna operacja. Bez niego nic się nie zapamiętuje.
    class Operacja {
    public:
        Operacja(Wypozyczalnia& wypozyczalnia, const QString& opis);
        ~Operacja();
        Operacja(const Operacja&) = delete;
        Operacja& operator=(const Operacja&) = delete;

    private:
        Wypozyczalnia& m_wypozyczalnia;
    };

    // Klasa wewnętrzna: czego dołożyć, żeby klient dostał rabat za komplet
    struct Podpowiedz {
        QString typ;             // pusty = nic się nie opłaca
        double doplata = 0.0;    // o tyle więcej zapłaci (bez kaucji)
        double rabat = 0.0;      // o tyle wzrośnie rabat
    };

    Wypozyczalnia(Repozytorium& repozytorium, const Zegar& zegar, const QString& oddzial);
    ~Wypozyczalnia();

    Wypozyczalnia(const Wypozyczalnia&) = delete;
    Wypozyczalnia& operator=(const Wypozyczalnia&) = delete;

    static constexpr int MAKS_GODZIN = 24;   // dłużej – na dni
    static constexpr int LATA_DANYCH = 6;    // tyle od końca roku trzymamy dane klientów (polityka prywatności)
    static constexpr double Z_CENNIKA = -1.0;   // opłata za uszkodzenie taka jak w cenniku

    // Wczytuje wszystko z repozytorium; dopóki się nie uda, niczego nie da się dodać ani zapisać
    bool wczytaj(QString* blad = nullptr);

    // Kolejka operacji do wysłania na serwer; nullptr = bez synchronizacji (np. w testach)
    void ustawKolejke(KolejkaSync* kolejka);

    // Login zalogowanego pracownika – zapisywany przy wypożyczeniu i zwrocie
    void ustawPracownika(const QString& login);
    QString pracownik() const;

    QString oddzial() const;
    const Zegar& zegar() const;
    const Cennik& cennik() const;
    bool zmienCennik(const Cennik& nowy, QString* blad = nullptr);   // obowiązuje od następnego wypożyczenia
    Zaplecze& zaplecze() const;   // odłożone, serwis, kasa, notatka, pracownicy – logika/zaplecze.h
    // Taryfa o podanym kluczu ("dzienna", "godzinowa", …); nieznany klucz = dzienna
    const StrategiaCeny& strategia(const QString& klucz = "dzienna") const;
    std::vector<const StrategiaCeny*> dostepneStrategie() const;   // do wyboru przy wypożyczeniu

    // --- Sprzęt ---
    const std::vector<std::unique_ptr<Sprzet>>& sprzet() const;
    const Sprzet* znajdzSprzet(const QString& uid) const;      // nullptr = nieznany tag
    bool dodajSprzet(std::unique_ptr<Sprzet> nowy, QString* blad = nullptr);   // UID unikalny i poprawny
    bool zmienStan(const QString& uid, StanSprzetu stan, QString* blad = nullptr);
    // Poprawić można sztukę, która jest u nas; nullptr + blad, gdy nieznana, gdzie indziej albo wypożyczona
    const Sprzet* sprzetDoPoprawy(const QString& uid, QString* blad = nullptr) const;
    // Typ, nazwa i cechy z podanej sztuki. Inny UID = nowa naklejka zamiast zniszczonej (Sprzet::staraNaklejka)
    bool zmienSprzet(const QString& uid, std::unique_ptr<Sprzet> poprawiony, QString* blad = nullptr);

    // --- Klienci ---
    const std::vector<Klient>& klienci() const;
    const Klient* znajdzKlienta(const QString& id) const;
    std::vector<const Klient*> szukajKlientow(const QString& fraza) const;   // telefon lub nazwisko
    bool dodajKlienta(const QString& imie, const QString& nazwisko, const QString& telefon,
                      QString* idNowego = nullptr, QString* blad = nullptr, const Klient::Dodatki& dodatki = {});
    // Klient, który już jest na liście z tym nazwiskiem i telefonem – żeby nie dodać go drugi raz; nullptr = nie ma
    const Klient* takiSamKlient(const QString& nazwisko, const QString& telefon) const;
    bool maPrzeterminowane(const QString& idKlienta) const;  // do ostrzeżenia przy wypożyczeniu
    QSet<QString> spoznieni() const;   // to samo dla całej listy klientów naraz: ID z przeterminowanym wypożyczeniem
    bool zmienKlienta(const QString& id, const QString& imie, const QString& nazwisko, const QString& telefon,
                      QString* blad = nullptr, const Klient::Dodatki* dodatki = nullptr);   // nullptr = bez zmian
    // Dwa wpisy tej samej osoby: wypożyczenia przechodzą na pierwszy, drugi znika, a braki pierwszego uzupełnia
    bool polaczKlientow(const QString& idZostaje, const QString& idZnika, QString* blad = nullptr);
    // Na prośbę klienta; nullptr + blad, gdy ma niezwrócony sprzęt albo rozliczenia trzeba jeszcze trzymać
    const Klient* klientDoUsuniecia(const QString& id, QString* blad = nullptr) const;
    bool usunKlienta(const QString& id, QString* blad = nullptr);
    // Kasuje dane osobowe klientów, których ostatnie wypożyczenie skończyło się za dawno; wynik – ilu osób
    int usunStareDane(QString* blad = nullptr);

    // --- Wypożyczenie ---
    // Sprawdzenie zeskanowanej sztuki: nullptr + blad, gdy nieznany tag albo sprzęt niedostępny
    const Sprzet* sprzetDoWypozyczenia(const QString& uid, QString* blad = nullptr) const;
    // ile – liczba dni, a w taryfie godzinowej godzin; rezerwacja – wydawana rezerwacja ze strony WWW, jej cena obowiązuje
    Wycena wycen(const QStringList& uidy, int ile, const QString& taryfa = "dzienna",
                 const Rezerwacja* rezerwacja = nullptr, bool sprowadzone = false,
                 const Cennik::Rabat& rabat = {}) const;
    // Dzienna, weekendowa albo tygodniowa – ta, w której te sztuki kosztują najmniej (tak samo wybiera strona WWW)
    QString najtanszaTaryfa(const QStringList& uidy, int dni) const;
    bool zInnegoOddzialu(const QString& uid) const;   // stoi u nas, ale należy do innego oddziału
    // To samo dla dowolnych sztuk i dnia odbioru – tak liczy też strona WWW (rezerwacje)
    // Cena rezerwacji: rodzaje zamiast konkretnych sztuk, w najtańszej taryfie (jej klucz w taryfa)
    static Wycena wycenRezerwacje(const QList<Rezerwacja::Pozycja>& pozycje, const Cennik& cennik, const QDate& od, int dni,
                                  QString* taryfa = nullptr);
    static Wycena wycenZestaw(const std::vector<const Sprzet*>& sztuki, const Cennik& cennik,
                              const StrategiaCeny& strategia, const QDate& od, int ile);
    bool wypozycz(const QString& idKlienta, const QStringList& uidy, int ile,
                  QString* idNowego = nullptr, QString* blad = nullptr, const QString& taryfa = "dzienna",
                  const Rezerwacja* rezerwacja = nullptr, bool sprowadzone = false, const Cennik::Rabat& rabat = {});
    // sprowadzone – klient zamówił sprzęt z innego oddziału: dopłata z oplaty.txt za każdą taką sztukę
    // W tej samej taryfie: dodatkowe dni albo (godzinowa) godziny
    bool przedluz(const QString& idWypozyczenia, int dodatkowe,
                  double* doplata = nullptr, QString* blad = nullptr);
    // Ile wyniesie dopłata za takie przedłużenie; niczego nie zmienia
    double kosztPrzedluzenia(const QString& idWypozyczenia, int dodatkowe) const;
    // Inna sztuka tego samego typu w tej samej cenie, np. za małe buty; niesprawna = stara idzie do serwisu, bez opłaty
    bool wymien(const QString& uidStarej, const QString& uidNowej, bool niesprawna, QString* blad = nullptr);

    Cennik::Rabat rabatStalegoKlienta(const QString& idKlienta) const;   // 0 %, gdy jeszcze się nie należy
    Podpowiedz podpowiedzKompletu(const QStringList& uidy, int ile, const QString& taryfa) const;
    // Nazwy wolnych sztuk w zamian za niedostępną: ten sam rodzaj i rozmiar, a gdy ich nie ma – najbliższe rozmiary
    QStringList podobneWolne(const QString& uid) const;

    // --- Płatności ---
    // Kwota ujemna = oddane klientowi; zero się nie zapisuje
    bool dodajPlatnosc(const QString& idWypozyczenia, double kwota, FormaPlatnosci forma, const QString& opis,
                       QString* blad = nullptr);
    const std::vector<Platnosc>& platnosci() const;

    // --- Cofanie pomyłek ---
    QString doCofniecia() const;           // opis ostatniej operacji; pusty = nie ma czego cofnąć
    double pieniadzeDoCofniecia() const;   // ile przyjęto (+) albo oddano (−) w tej operacji
    // Wypożyczenie zostaje jako „cofnięte” za 0 zł, zwrot otwiera umowę z powrotem, przedłużenie wraca do starego terminu
    bool cofnij(QString* blad = nullptr);

    // --- Zwrot ---
    // Otwarte wypożyczenie, w którym jest niezwrócona sztuka o tym UID (nullptr = brak)
    const Wypozyczenie* wypozyczenieSprzetu(const QString& uid) const;
    // oplata – za uszkodzenie, gdy naprawa kosztuje mniej niż w cenniku (wyższej regulamin nie dopuszcza)
    // zaSpoznienie, powod – obniżona kara, np. gdy spóźnienie nie było z winy klienta
    bool zwroc(const QString& uid, bool uszkodzony,
               WynikZwrotu* wynik = nullptr, QString* blad = nullptr, double oplata = Z_CENNIKA,
               double zaSpoznienie = Z_CENNIKA, const QString& powod = {});
    bool zglosZgubienie(const QString& uid, WynikZwrotu* wynik = nullptr, QString* blad = nullptr,
                        double oplata = Z_CENNIKA, double zaSpoznienie = Z_CENNIKA, const QString& powod = {});
    // Ile klient zapłaci, gdy ta sztuka wróci teraz w podanym stanie; niczego nie zmienia
    WynikZwrotu kosztZwrotu(const QString& uid, StanSprzetu stan, double oplata = Z_CENNIKA,
                            double zaSpoznienie = Z_CENNIKA) const;
    // Po naprawie: ile najwyżej można oddać z opłaty za uszkodzenie przy ostatnim zwrocie tej sztuki (0 = nic).
    // wypozyczenie – to, z którego wróciła uszkodzona
    double doOddania(const QString& uid, const Wypozyczenie** wypozyczenie = nullptr) const;
    bool oddajRoznice(const QString& uid, double kwota, QString* blad = nullptr);   // zmniejsza karę tej sztuki

    // --- Inne oddziały ---
    // Ile klient zapłaci za zwrot tej sztuki tutaj (kary i dopłata); niczego nie zmienia
    WynikZwrotu kosztZwrotuObcego(const ObceWypozyczenie& obce, const QString& uid, bool uszkodzony,
                                  double oplata = Z_CENNIKA) const;
    // Zwrot sprzętu wypożyczonego w innym oddziale: sztuka zostaje u nas, operacja idzie na serwer
    bool zwrocObce(ObceWypozyczenie& obce, const QString& uid, bool uszkodzony,
                   WynikZwrotu* wynik = nullptr, QString* blad = nullptr, double oplata = Z_CENNIKA);
    // Zmiany zrobione przez inne oddziały (wiersze tabel sprzet i pozycje_wypozyczenia z serwera);
    // opisy – co się zmieniło, puste = nic. Wołać tylko przy pustej kolejce.
    bool zastosujZSerwera(const QJsonArray& sprzet, const QJsonArray& zwroty,
                          QStringList* opisy = nullptr, QString* blad = nullptr);
    // Zamówienia: zamawia oddział docelowy, wysyła ten, w którym sprzęt leży, dostawę przyjmuje docelowy
    bool zamow(const Sprzet& sztuka, QString* idNowego = nullptr, QString* blad = nullptr);
    bool anulujZamowienie(Zamowienie zamowienie, QString* blad = nullptr);
    bool wyslijZamowienie(Zamowienie zamowienie, QString* blad = nullptr);
    bool przyjmijDostawe(Zamowienie zamowienie, QString* blad = nullptr);
    // Najwyższy numer wypożyczenia tego oddziału na serwerze – nowe dostaną wyższy
    void ustawNumerZSerwera(int najwyzszy);

    // --- Rezerwacje i konta ze strony WWW ---
    void ustawRezerwacje(const QList<Rezerwacja>& rezerwacje);   // czekające w tym oddziale, prosto z serwera
    const QList<Rezerwacja>& rezerwacje() const;
    // Klient z konta na stronie: ten, który ma już to konto, albo ta sama osoba bez konta, albo nowy.
    // Imię, nazwisko i telefon bierze z konta – klient sam je tam poprawia.
    // Rezerwacja przez telefon nie ma konta: ta sama osoba z listy (jej dane się nie zmieniają) albo nowa.
    bool klientZKonta(const Klient& konto, QString* idKlienta = nullptr, QString* blad = nullptr);
    // Ile sztuk tego rodzaju i rozmiaru zostaje wolnych w kolejnych dniach od podanego, po odjęciu rezerwacji (ujemne = brakuje)
    QList<int> wolneWDniach(const Rezerwacja::Pozycja& pozycja, const QDate& od, int dni, const QString& pomin = {}) const;
    // ID rezerwacji, dla których zabraknie sprzętu, np. coś się zepsuło albo nie wróciło na czas.
    // wydawane – sztuki, które mają teraz wyjść do dnia doDnia (sprawdza wtedy tylko te rodzaje i rozmiary);
    // pomin – rezerwacja, którą właśnie wydajemy
    QStringList zagrozoneRezerwacje(const QStringList& wydawane = {}, const QDate& doDnia = {},
                                    const QString& pomin = {}) const;
    QList<Rezerwacja::Pozycja> rodzajeIRozmiary() const;   // co oddział w ogóle ma, bez powtórzeń, po kolei

    // --- Listy (także dla raportów) ---
    const std::vector<Wypozyczenie>& wypozyczenia() const;
    const Wypozyczenie* znajdzWypozyczenie(const QString& id) const;
    std::vector<const Wypozyczenie*> otwarte() const;
    std::vector<const Wypozyczenie*> przeterminowane() const;   // wg zegar().teraz()
    // Otwarte wypożyczenia bez skanowania: nazwisko, telefon albo numer (np. "12" lub "ZAKOPANE-000012")
    std::vector<const Wypozyczenie*> szukajOtwartych(const QString& fraza) const;

private:
    // Jedna zmiana w operacji, którą można cofnąć
    struct Krok {
        struct Sztuka {
            QString uid;
            StanSprzetu przed;
            QString lokalizacja;   // przed zmianą
            StanSprzetu po;
        };
        QString idWypozyczenia;
        std::optional<Wypozyczenie> przed;   // brak = to było nowe wypożyczenie
        std::vector<Sztuka> sprzet;
    };
    void zapamietaj(Krok krok);   // tylko w trakcie Operacja

    // Od którego dnia mamy każdą sztukę: dostępną od dziś, wypożyczoną – dzień po terminie zwrotu
    // (może wrócić dopiero wieczorem). Spóźnione, zepsute i w drodze się nie liczą.
    QList<QDate> odKiedyWolne(const Rezerwacja::Pozycja& pozycja, const QStringList& wydawane, const QDate& doDnia) const;
    const StrategiaCeny* znajdzStrategie(const QString& klucz) const;   // nullptr = nie ma takiej
    // Ceny sztuk za okres liczony od podanego dnia, z rabatami za komplety
    Wycena policz(const QStringList& uidy, const QDate& od, int ile, const StrategiaCeny& strategia) const;
    void zastosujRezerwacje(Wycena& wycena, const QStringList& uidy, int ile, const Rezerwacja& rezerwacja) const;
    bool moznaDodawac(QString* blad) const;   // false, gdy dane nie zostały wczytane
    bool zapiszWszystko(QString* blad);
    Wypozyczenie przedluzone(Wypozyczenie w, int dodatkowe, double* doplata) const;
    // Dopisuje operację do kolejki: wiersze podanych sztuk sprzętu i (gdy jest) wypożyczenia z pozycjami
    void zglos(const QString& typ, const QString& uid, const QStringList& uidySprzetu,
               const Wypozyczenie* wypozyczenie = nullptr, const QString& idRezerwacji = {});
    void zglosDane(const QString& typ, const QString& uid, QJsonObject dane);
    QString noweIdWypozyczenia() const;    // "<ODDZIAL>-000123"
    QString noweIdKlienta() const;         // "K000001"
    // Czyści pola i sprawdza je; wspólne dla nowego i poprawianego klienta
    static bool sprawdzKlienta(QString& imie, QString& nazwisko, QString& telefon, bool grupa, QString* blad);
    static Klient::Dodatki czysteDodatki(Klient::Dodatki dodatki);
    // Zapisuje m_klienci, a gdy się nie uda, przywraca listę sprzed zmiany
    bool zapiszKlientow(std::vector<Klient> poprzedni, QString* blad);
    QMap<QString, QDate> terminyDanych() const;   // ID klienta → do kiedy trzymać dane; bez wypożyczeń nie ma go na liście
    bool sprawdzSprzet(const Sprzet& sztuka, QString* blad) const;   // dane dadzą się zapisać i odczytać
    // Wstawia sztukę w miejsce tej o podanym UID, nieznaną dopisuje, nullptr usuwa. Zwraca poprzednią,
    // więc drugie wywołanie z nią cofa zmianę.
    std::unique_ptr<Sprzet> podmienSprzet(const QString& uid, std::unique_ptr<Sprzet> sztuka);
    bool przeniesSprzet(const QString& uid, StanSprzetu stan, const QString& lokalizacja, QString* blad);
    Sprzet* sprzetDoZmiany(const QString& uid);
    Wypozyczenie* wypozyczenieDoZmiany(const QString& uid);
    // Kary za sztukę oddaną teraz w podanym stanie
    WynikZwrotu policzKary(const Wypozyczenie& w, const Sprzet& sztuka, StanSprzetu nowyStan, double oplata,
                           double zaSpoznienie = Z_CENNIKA) const;
    // Wspólne dla zwroc() i zglosZgubienie(): kary, data zwrotu, nowy stan, ewentualne zamknięcie
    bool zakonczSztuke(const QString& uid, StanSprzetu nowyStan, WynikZwrotu* wynik, QString* blad,
                       double oplata, double zaSpoznienie, const QString& powod);

    Repozytorium& m_repozytorium;
    const Zegar& m_zegar;
    QString m_oddzial;
    QString m_pracownik;
    bool m_wczytane = false;

    std::vector<std::unique_ptr<Sprzet>> m_sprzet;
    std::vector<Klient> m_klienci;
    std::vector<Wypozyczenie> m_wypozyczenia;
    Cennik m_cennik;
    std::vector<std::unique_ptr<StrategiaCeny>> m_strategie;   // pierwsza = dzienna
    KolejkaSync* m_kolejka = nullptr;
    int m_numerZSerwera = 0;
    std::vector<Platnosc> m_platnosci;

    bool m_trwaOperacja = false;
    QString m_opisOperacji;
    std::vector<Krok> m_kroki;             // ostatnia operacja
    std::size_t m_platnosciPrzed = 0;      // jej płatności: od tej…
    std::size_t m_platnosciPo = 0;         // …do tej (bez niej)
    QMap<QString, int> m_zostaloPo;        // wypożyczenie → ile sztuk miał klient po operacji
    QList<Rezerwacja> m_rezerwacje;
    std::unique_ptr<Zaplecze> m_zaplecze;
};
