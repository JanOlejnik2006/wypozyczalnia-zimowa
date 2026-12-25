# Wypożyczalnia sprzętu sportowego

Projekt zaliczeniowy z programowania obiektowego w C++ – sieć wypożyczalni sprzętu zimowego.
Autorzy: Jan Olejnik, Mateusz Mazur.

Budowanie i testy odpalają się same na GitHubie na Linuksie, Windowsie i macOS:

| Gałąź | Status budowania i testów |
|---|---|
| `main` – wydanie | [![Budowanie main](https://github.com/JanOlejnik2006/wypozyczalnia-zimowa/actions/workflows/budowanie.yml/badge.svg?branch=main)](https://github.com/JanOlejnik2006/wypozyczalnia-zimowa/actions/workflows/budowanie.yml?query=branch%3Amain) |
| `develop` – bieżąca praca | [![Budowanie develop](https://github.com/JanOlejnik2006/wypozyczalnia-zimowa/actions/workflows/budowanie.yml/badge.svg?branch=develop)](https://github.com/JanOlejnik2006/wypozyczalnia-zimowa/actions/workflows/budowanie.yml?query=branch%3Adevelop) |

| Folder | Zawartość |
|---|---|
| `app/` | aplikacja (C++17, Qt 6) |
| `czytnik/` | czytnik NFC: program na ESP32-C6 i obudowa |
| `db/` | baza na serwerze (Supabase): `schema.sql` dla nowej, `aktualizacja-….sql` dla istniejącej, `towar.sql` – sprzęt trzech oddziałów – dodatek |
| `www/` | strona dla klientów: stany magazynowe, cennik, mapa oddziałów, konta i rezerwacje, regulamin i polityka prywatności (serwer w C++) – dodatek |

## Budowanie

Potrzebne: CMake i Qt 6 z modułem Qt Serial Port.
macOS: `brew install cmake ninja qt`.
Windows: Qt z qt.io – Qt 6.x „MinGW 64-bit” + Qt Serial Port, w Build Tools: MinGW, CMake, Ninja;
w `PATH`: `C:\Qt\6.x.x\mingw_64\bin`, `C:\Qt\Tools\mingw…_64\bin`, `C:\Qt\Tools\CMake_64\bin`, `C:\Qt\Tools\Ninja`.

Najprościej – skrypt, który sam znajdzie Qt, zbuduje i uruchomi aplikację:
macOS/Linux `app/odpal.sh`, Windows dwuklik na `app\odpal.cmd`.

Symulacja ruchu z zegarem 20 razy szybszym, tylko w pamięci: `app/odpal.sh --symulacja 20` (Windows: `app\odpal.cmd --symulacja 20`), po zalogowaniu kod trybu debugowania.

Ręcznie, z folderu `app/` (tam też trzeba uruchamiać aplikację):

```bash
cmake -S . -B build -G Ninja && cmake --build build && ./build/wypozyczalnia
```

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.x.x/mingw_64; cmake --build build; .\build\wypozyczalnia.exe
```

Testy (z folderu `app/`, po zbudowaniu): `ctest --test-dir build --output-on-failure`

Strona WWW (z folderu `app/`, po zbudowaniu): `./build/www/strona_www`, potem http://localhost:8080

Zanim strona trafi do klientów:
- `dane/firma.txt` – dane firmy do stopki i dokumentów, `dane/oddzialy.txt` – telefony, położenie i godziny otwarcia, także w święta (wzory w `dane_przykladowe/`)
- serwer z Ubuntu 26.04 i domeną: `sudo www/serwer/zainstaluj.sh adres-strony.pl` (może być darmowy `nazwa.duckdns.org`) buduje stronę i ustawia https (Caddy) oraz autostart; to samo polecenie po `git pull` wgrywa nową wersję
- bez skrzynki pocztowej publiczna strona działa, ale konta i rezerwacje są wyłączone; logowanie kluczem dostępu (passkey) włącza `db/aktualizacja-1.8.0.sql`
- `config.txt` – adres strony (https, np. przez Caddy) i skrzynka, z której idą wiadomości; `secrets.txt` – hasło do skrzynki i klucz tajny Supabase (`sb_secret_…`)
- Supabase, SQL Editor: `db/aktualizacja-1.6.0.sql` włącza konta i rezerwacje, `db/aktualizacja-1.7.0.sql` rezerwacje przez telefon i godzinę odbioru; `db/zamkniecie-dostepu.sql` zamyka bazę dla klucza publicznego, gdy wszystkie komputery mają już wersję 1.6.0 i klucz tajny

## Historia wersji

### 1.9.0 (2026-12-25)
- symulacja ruchu z zegarem 20 razy szybszym: tłok rano i po południu, noc i święta pomijane; z menu trybu debugowania albo `--symulacja 20`
- pasek stanu pokazuje symulowaną datę i godzinę, pauza zatrzymuje też zegar
- towar w trzech oddziałach: 522 sztuki w pełnych rozmiarówkach (`db/towar.sql`)

### 1.8.2 (2026-12-25) – hotfix
- podgląd wpisywanego PIN-u przy jego ustawianiu i zmianie
- kierownik nadaje role pracownikom i kierownikom; konta administratorów zmienia tylko administrator
- wyższą rolę można wybrać od razu przy dodawaniu osoby – ustawia ona wtedy PIN na miejscu

### 1.8.1 (2026-12-25) – hotfix
- zwykły pracownik nie ma już uprawnień kierownika, gdy na liście nie ma żadnego; program przy starcie każe wtedy ustawić administratora
- nowa rola: administrator może wszystko, tylko on nadaje role, zmienia konta kierowników i przywraca kopie danych
- zwykłych pracowników dodaje, zmienia i usuwa tylko kierownik albo administrator
- PIN ustawia sobie sam pracownik przy pierwszym logowaniu; kierownik może go tylko wyczyścić, a swój każdy zmienia w menu Plik
- łatwe PIN-y są odrzucane, a kierownik z przykładowym musi go zmienić przy logowaniu

### 1.8.0 (2026-12-25)
- dane klientów w plikach zaszyfrowane; klucz w sejfie systemu (Windows, macOS, Linux), kod zapasowy dla kierownika
- rezerwacje: anulowanie kilku zaznaczonych naraz
- połączenie z bazą tylko przez https i z kluczem tajnym; klucz publiczny nie ma już dostępu do bazy
- strona WWW: logowanie kluczem dostępu (passkey), coraz dłuższa przerwa po 5 złych hasłach, nowe hasło zdejmuje blokadę
- strona WWW: limity wiadomości, zapytań i połączeń, łatwe hasła odrzucane, wylogowanie po 7 dniach
- strona WWW: instalacja na serwerze z Ubuntu jednym poleceniem – https, autostart, darmowy adres z DuckDNS

### 1.7.1 (2026-12-25) – hotfix
- strona WWW: wygląd do wyboru u góry strony – jak w systemie (domyślnie), jasny albo ciemny

### 1.7.0 (2026-12-25)
- wypożyczenie: najtańsza taryfa i kwoty przed zapisem, kilka zaczętych naraz, dobór rozmiaru, podpowiedź tańszego kompletu, rabat z powodem i rabat stałego klienta, umowa PDF
- zwrot: wymiana sprzętu, seria zwrotów od różnych klientów, cennik drobnych napraw, przedłużanie kilku wypożyczeń, cofnięcie ostatniej operacji
- płatności gotówką i kartą, kalkulator reszty, wpłaty i kary klienta w jednym miejscu, zamknięcie dnia z rozliczeniem kasy
- zakładka „Dziś” z notatką dla następnej zmiany; skan z dowolnej zakładki otwiera właściwy ekran
- rezerwacje: przez telefon, zmiana terminu, godzina odbioru, odkładanie sprzętu skanem, kalendarz na tydzień, lista na jutro
- sprzęt: karta i historia, inwentaryzacja, stan wielu sztuk naraz, serwis i przypomnienie o przeglądzie
- raporty: przychód z wykresem i porównaniem, nieużywany sprzęt, brakujące rozmiary, pracownicy, zamknięcia dnia
- cennik, godziny otwarcia i pracownicy zmieniane w programie, rola kierownika, blokada po bezczynności
- codzienna kopia danych i jej przywracanie; wielkość liter, ciemny motyw, zapamiętane okno i kolumny
- strona WWW: cały zestaw na jednym ekranie, rozmiar z długości stopy, godzina odbioru, pytania i odpowiedzi

### 1.6.0 (2026-12-24)
- nowa strona WWW: stany magazynowe, cennik, mapa oddziałów z godzinami otwarcia, konta klientów i rezerwacje, regulamin i polityka prywatności
- ekran „Rezerwacje”: wydanie sprzętu w cenie z dnia rezerwacji i anulowanie; klient z kontem na stronie trafia na listę klientów
- klienci: poprawianie danych, usuwanie na prośbę i automatyczne po 6 latach
- zwrot bez skanowania: wypożyczenie po nazwisku, telefonie albo numerze
- sprzęt: poprawianie danych, wymiana zniszczonej naklejki, niższa opłata za uszkodzenie i oddanie różnicy po naprawie
- jedno okno programu na komputerze, długie listy z serwera pobierane w całości, czytelny pasek czytnika w ciemnym motywie
- symulacja ruchu na prezentację (tryb debugowania): 1000 wymyślonych sztuk, wypożyczenia i zwroty na żywo, bez zapisu w plikach i na serwerze

### 1.5.1 (2026-12-24) – hotfix
- uszkodzony plik z danymi: aplikacja pokazuje plik i linię do poprawienia i się zamyka; wcześniej otwierała się z pustymi listami, a dodanie klienta kasowało pozostałych
- nazwa z samego średnika i brak oddziału w `config.txt` nie psują już plików z danymi

### 1.5.0 (2026-12-22)
- zwrot sprzętu wypożyczonego w innym oddziale: wypożyczenie z serwera, kary i dopłata liczone od razu (`oplaty.txt`)
- zakładka „Inne oddziały”: dostępny sprzęt w innych oddziałach, zamawianie, wysyłka i przyjęcie dostawy
- zmiany zrobione w innych oddziałach pobierają się z serwera; nowy oddział sam pobiera swój sprzęt
- raport stanu magazynu
- strona WWW z dostępnością sprzętu, serwer w C++ (`www/`)

### 1.4.0 (2026-12-22)
- taryfy godzinowa, weekendowa i tygodniowa obok dziennej; rabat za komplet (`komplety.txt`)
- logowanie pracowników PIN-em przy starcie; przy wypożyczeniu i zwrocie zapisuje się, kto je obsłużył (przykładowe konta: `anna` 1111, `marek` 2222)
- raport najpopularniejszego sprzętu – sztuki i typy
- dane przykładowe pod prezentację: więcej sprzętu i klientów, gotowe wypożyczenia (zamknięte, otwarte, po terminie)

### 1.3.0 (2026-12-14)
- synchronizacja z serwerem Supabase: każda zmiana trafia do kolejki `dane/kolejka_sync.txt` i jest wysyłana, gdy jest internet (tryb offline)
- pasek stanu: stan serwera (online / offline / błąd) i liczba operacji w kolejce
- przykładowe dane na serwerze bez wypożyczeń Zakopanego

### 1.2.1 (2026-12-13) – hotfix
- Zwrot: zaznaczanie kilku sztuk naraz (skan zaznacza, „Zaznacz wszystkie”), uszkodzenie osobno dla każdej sztuki, jedno rozliczenie dla wszystkich

### 1.2.0 (2026-12-09)
- czytnik: buzzer na GPIO5 – pisk przy odczycie tagu i przy błędzie PN532
- czytnik: schemat połączeń z pinoutem płytek (`czytnik/schemat_polaczen.svg`), opis w `czytnik/README.md`, nowe zdjęcia
- zewnętrzna dioda WS2812B zasilana z 5V
- gałąź `develop`, status budowania i testów `main` i `develop`, historia wersji

### 1.1.1 (2026-12-08) – hotfix
- GitHub Actions na Linuksie: biblioteki z pamięci podręcznej i limity czasu pobierania – budowanie nie wisi na wolnych serwerach Ubuntu

### 1.1.0 (2026-12-08)
- czytnik: dioda WS2812B – żółta przy starcie, zielona gdy gotowy, 3 niebieskie mignięcia przy odczycie tagu, czerwona przy błędzie PN532
- skrypty budujące i uruchamiające aplikację: `app/odpal.sh` (macOS, Linux), `app/odpal.cmd` (Windows)

### 1.0.0 (2026-12-08) – MVP
- raporty do plików .txt: aktualne wypożyczenia, przeterminowane, przychód (`Raport` z klasą wewnętrzną `Wiersz`)
- ekrany Sprzęt (zmiana stanu, dodawanie sprzętu ze skanu), Klienci, Przeterminowane, Raporty
- testy jednostkowe Qt Test: ceny i kary, pliki danych, logika wypożyczalni – uruchamiane w GitHub Actions

### 0.6.0 (2026-12-08)
- ekran Wypożyczenie: wybór lub dodanie klienta, skanowanie sprzętu, wycena na żywo, zatwierdzenie
- ekran Zwrot: zwrot (także uszkodzonego sprzętu), zgubienie, przedłużenie, rozliczenie kar i kaucji

### 0.5.0 (2026-12-07)
- `sprzet.txt`: odczyt i zapis sprzętu z cechami każdego rodzaju
- `Wypozyczalnia`: wczytanie i sprawdzenie danych, wypożyczenie, zwrot, kary za spóźnienie, uszkodzenie i zgubienie, przedłużenie

### 0.4.0 (2026-12-06)
- pliki danych: cennik, klienci, wypożyczenia i pozycje; folder danych tworzony z danych przykładowych
- model: `Sprzet` i rodzaje (narty, snowboard, buty, kask, kijki), `Klient`, `Wypozyczenie` z `Pozycja`, `StrategiaCeny` z `CenaDzienna`
- GitHub Actions: budowanie na Linuksie, Windowsie (MinGW) i macOS

### 0.3.1 (2026-12-06) – hotfix
- menu zawsze w oknie aplikacji, także na macOS

### 0.3.0 (2026-12-06)
- interfejsy klas MVP (nagłówki)
- `Zegar` z symulacją czasu; czytniki: NFC przez USB i wpisywanie UID z klawiatury
- okno główne: zakładki, panel czytnika, pasek stanu, tryb debugowania

### 0.2.0 (2026-12-05)
- baza na serwerze Supabase: schemat i dane przykładowe
- aplikacja Qt 6: połączenie z czytnikiem (wykrywanie po USB), podgląd czytnika, test środowiska

### 0.1.0 (2026-12-05)
- czytnik NFC: program na ESP32-C6 + PN532 (I2C) z obsługą zawieszeń PN532, obudowa (modele 3D, zdjęcia)
