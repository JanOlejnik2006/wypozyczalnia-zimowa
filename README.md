# Wypożyczalnia sprzętu sportowego

Projekt zaliczeniowy z programowania obiektowego w C++ – sieć wypożyczalni sprzętu zimowego.

Pracownik przykłada sprzęt z naklejką NFC do czytnika (ESP32-C6 + PN532), czytnik wysyła UID do
aplikacji na komputerze, a aplikacja obsługuje wypożyczenia, zwroty, cennik, kary i raporty.
Dane są trzymane w plikach tekstowych, a synchronizacja z serwerem (Supabase) jest dodatkiem.

## Struktura

| Folder | Zawartość |
|---|---|
| `czytnik/` | czytnik NFC: program na ESP32-C6 (`czytnik_nfc/`), obudowa (`obudowa/`), opis |
| `app/` | aplikacja w C++ i Qt 6 – budowanie: [app/README.md](app/README.md) |
| `db/` | baza na serwerze (Supabase): schemat, dane przykładowe – [db/README.md](db/README.md) |
| `docs/` | wymagania, sprawozdanie |

Wymagania prowadzącego i jak je spełniamy: [docs/WYMAGANIA.md](docs/WYMAGANIA.md).
Szczegóły czytnika: [czytnik/README.md](czytnik/README.md).