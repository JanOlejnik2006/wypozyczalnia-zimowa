# Wymagania projektu i sposób ich spełnienia

Projekt: **Sieć wypożyczalni sprzętu zimowego** – aplikacja w C++ z czytnikiem NFC (ESP32-C6 + PN532).

Legenda statusu: ✅ gotowe / uzgodnione · 🟡 w trakcie · ⬜ do zrobienia

## 1. Wymagania dotyczące programu

| Wymaganie prowadzącego | Jak je spełniamy | Status |
|---|---|---|
| **Technika obiektowa – dziedziczenie** | `Sprzet` → `Narty`, `Snowboard`, `Buty`, `Kask`, `Kijki` (każda klasa ma własne cechy: długość, rozmiar, DIN…); `Czytnik` → `CzytnikSerial`, `CzytnikKlawiatura`; `Repozytorium` → `RepozytoriumPlikowe`, `RepozytoriumSupabase` | ⬜ |
| **Polimorfizm** | wspólna obsługa różnych rodzajów sprzętu, czytników (ESP / klawiatura), repozytoriów (pliki / serwer), sposobów liczenia ceny i raportów przez wskaźnik lub referencję do klasy bazowej | ⬜ |
| **Klasy abstrakcyjne** | `Sprzet`, `Czytnik`, `Repozytorium`, `StrategiaCeny`, `Raport` – każda z co najmniej jedną metodą czysto wirtualną | ⬜ |
| **Klasy wewnętrzne** | `Wypozyczenie::Pozycja` (jedna sztuka sprzętu w wypożyczeniu), `Raport::Wiersz` (wiersz raportu), `KolejkaSync::Operacja` (operacja czekająca na wysłanie) | ⬜ |
| **Język C++** | C++17 + Qt 6, budowanie przez CMake | 🟡 |
| **Prezentacja danych z użyciem biblioteki graficznej** | **Qt 6 (Widgets)** – okna, menu, tabele, pasek stanu (oddział, online/offline, kolejka, data) | ⬜ |
| **Odczyt danych z plików tekstowych (baza danych)** | `sprzet.txt`, `klienci.txt`, `wypozyczenia.txt`, `cennik.txt`, `config.txt` – jeden rekord w linii, pola rozdzielone `;` | ⬜ |
| **Zapis danych do pliku** | każda zmiana zapisywana od razu do plików; operacje do wysłania na serwer w `kolejka_sync.txt` | ⬜ |
| **Raport z działania programu do pliku tekstowego** | folder `raporty/`, plik z datą w nazwie; raporty: aktualne wypożyczenia, przeterminowane, przychód, najpopularniejszy sprzęt, stan magazynu | ⬜ |
| **Zespół 3-osobowy** | zespół liczy **2 osoby** – uzgodnione z prowadzącym | ✅ |

## 2. Wymagania dotyczące sprawozdania

| Element sprawozdania | Co w nim umieścimy | Status |
|---|---|---|
| **Temat pracy** | System obsługi sieci wypożyczalni sprzętu zimowego z czytnikiem NFC | ⬜ |
| **Nazwiska autorów** | 2 osoby | ⬜ |
| **Wstęp teoretyczny** | programowanie obiektowe (dziedziczenie, polimorfizm, klasy abstrakcyjne i wewnętrzne); RFID/NFC 13,56 MHz i standard ISO14443A; magistrala I2C; komunikacja szeregowa UART/USB; REST API i synchronizacja offline | ⬜ |
| **Opis implementacji z fragmentami kodu** | hierarchie klas, formaty plików, protokół czytnika, kolejka synchronizacji, liczenie ceny i kar | ⬜ |
| **Przykłady działania ze zrzutami ekranu** | menu, wypożyczenie przez skan tagu, zwrot z karą, lista przeterminowanych, wygenerowany raport, zdjęcie czytnika | ⬜ |
| **Wnioski** | co się udało, problemy (np. odczyt tagów przy metalu, reset ESP przy otwarciu portu), możliwe rozszerzenia | ⬜ |

## 3. Czytnik NFC (ESP32-C6 + PN532)

| Założenie | Jak zrealizowane | Status |
|---|---|---|
| Odczyt UID naklejki i przekazanie do programu | PN532 przez I2C (adres 0x24), UID wysyłany przez USB – [czytnik/czytnik_nfc](../czytnik/czytnik_nfc/czytnik_nfc.ino) | ✅ |
| Protokół | `READY`, `TAG:<UID>`, `ERR:NO_PN532`, `INFO:...`; na `PING` odpowiedź `PONG` – opis w [czytnik/README.md](../czytnik/README.md) | ✅ |
| Podwójny odczyt | ten sam UID wysyłany raz – dopóki tag leży przy czytniku i 2,5 s po zabraniu | ✅ |
| Nieznany tag | komunikat „nieznany tag”; nowy sprzęt dodawany osobnym przyciskiem | ✅ |
| Tryb pracy (wypożyczenie / zwrot) | wybierany w aplikacji na PC – czytnik pozostaje prosty | ⬜ |
| Sygnalizacja odczytu (dodatek) | dioda WS2812B na ESP | ⬜ |

## 4. Funkcje aplikacji

### MVP – wersja, która sama spełnia wszystkie wymagania

| Funkcja | Status |
|---|---|
| Sprzęt: rodzaje, stany (dostępny, wypożyczony, w transporcie, w serwisie, uszkodzony, zgubiony), UID, oddział macierzysty, lokalizacja | ⬜ |
| Klienci: imię, nazwisko, telefon (dane fikcyjne – RODO); klient wyszukiwany w aplikacji po telefonie lub nazwisku, nowy dodawany ręcznie | ⬜ |
| Wypożyczenie wielu sztuk naraz, kaucja, zwrot częściowy, przedłużenie | ⬜ |
| Przebieg: wybór trybu → wybór klienta (wyszukanie lub dodanie nowego) → skan sprzętu → podsumowanie ceny → zatwierdzenie | ⬜ |
| Cennik dzienny, kary za spóźnienie, uszkodzenie i zgubienie | ⬜ |
| Lista przeterminowanych wypożyczeń | ⬜ |
| Raporty do pliku .txt | ⬜ |
| Symulowany czas („przesuń zegar o X dni”) do prezentacji | ⬜ |
| Czytnik zastępczy z klawiatury (testy bez ESP) | ⬜ |

### Dodatki – usprawnienia ponad wymagania

| Funkcja | Status |
|---|---|
| Synchronizacja z serwerem Supabase, tryb offline z kolejką operacji | ⬜ |
| Wiele oddziałów: lokalizacja sprzętu, zwrot w innym oddziale z dopłatą (tylko online) | ⬜ |
| Dostępność sprzętu w innych punktach i zamawianie z innego oddziału z dopłatą (tylko online) | ⬜ |
| Stawki godzinowe, weekendowe, tygodniowe; komplety tańsze niż sztuki osobno | ⬜ |
| Strona WWW z backendem w C++ – podgląd dostępności sprzętu | ⬜ |
| Logowanie pracowników | ⬜ |

## 5. Podział pracy (MVP)

Każdy z nas **samodzielnie** spełnia wszystkie wymagania dotyczące programu – własnym kodem.
Interfejsy klas (nagłówki `.h`) są wspólne, w `app/src/`.

| Wymaganie prowadzącego | Jan Olejnik | Mateusz Mazur |
|---|---|---|
| Klasa abstrakcyjna | `Czytnik`, `Repozytorium` | `Sprzet`, `StrategiaCeny`, `Raport` |
| Dziedziczenie | `CzytnikSerial`, `CzytnikKlawiatura`, `RepozytoriumPlikowe` | `Narty`, `Snowboard`, `Buty`, `Kask`, `Kijki`, `CenaDzienna`, raporty |
| Polimorfizm | GUI używa `Czytnik*`, `Wypozyczalnia` używa `Repozytorium&` | cechy sprzętu przez `Sprzet&`, ceny przez `StrategiaCeny&`, raporty przez `Raport*` |
| Klasa wewnętrzna | `Cennik::Stawka`, `Wypozyczalnia::Wycena`, `Wypozyczalnia::WynikZwrotu` | `Wypozyczenie::Pozycja`, `Raport::Wiersz` |
| Biblioteka graficzna (Qt) | okno główne, pasek stanu, ekrany Wypożyczenie i Zwrot | ekrany Sprzęt, Klienci, Przeterminowane, Raporty |
| Odczyt z plików (baza) | `sprzet.txt`, `cennik.txt` | `klienci.txt`, `wypozyczenia.txt`, `pozycje.txt` |
| Zapis do pliku | `sprzet.txt` | `klienci.txt`, `wypozyczenia.txt`, `pozycje.txt` |
| Raport do pliku .txt | `RaportPrzeterminowanych` | `Raport` (zapis do pliku), `RaportWypozyczen`, `RaportPrzychodu` |
| Pozostałe klasy | `Zegar`, `Cennik`, `Wypozyczalnia` (logika wypożyczeń i zwrotów) | `Klient`, `Wypozyczenie` |

`RepozytoriumPlikowe` jest rozdzielone na dwa pliki, żeby nie pracować w tym samym:

| Plik | Autor | Zawartość |
|---|---|---|
| `dane/repozytorium_plikowe.cpp` | Jan | konstruktor, `przygotuj()`, odczyt/zapis linii, sprzęt, cennik |
| `dane/repozytorium_plikowe_wypozyczenia.cpp` | Mateusz | klienci, wypożyczenia, pozycje |
