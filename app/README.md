# Aplikacja – budowanie i uruchamianie

C++17, CMake, **Qt 6** – jedyna biblioteka projektu:

| Moduł Qt | Do czego |
|---|---|
| Qt Widgets | okna aplikacji |
| Qt SerialPort | czytnik NFC przez USB |
| Qt Network | serwer Supabase (HTTP), JSON jest wbudowany w Qt |

## Struktura

| Ścieżka | Zawartość |
|---|---|
| `src/` | kod aplikacji – każdy nowy plik `.cpp`/`.h` dodaje się do budowania sam |
| `src/polaczenie_czytnika.h/.cpp` | połączenie z czytnikiem NFC: wykrywanie portu, sygnały `tagOdczytany`, `gotowyDoPracy`… |
| `narzedzia/test_srodowiska.cpp` | sprawdza Qt, czytnik i połączenie z serwerem |
| `narzedzia/podglad_czytnika.cpp` | podgląd na żywo tego, co wysyła czytnik NFC – do testów i debugowania |
| `config.example.txt` | wzór konfiguracji stanowiska → skopiować jako `config.txt` |
| `secrets.example.txt` | wzór pliku z kluczem do serwera → skopiować jako `secrets.txt` |
| `raporty/` | tu aplikacja zapisuje raporty |

`config.txt`, `secrets.txt`, raporty i folder `build/` nie trafiają do repo.

## Czytnik NFC w aplikacji

```cpp
PolaczenieCzytnika czytnik;
QString port = PolaczenieCzytnika::znajdzPort();   // sam znajduje czytnik
czytnik.polacz(port);
connect(&czytnik, &PolaczenieCzytnika::tagOdczytany, [](const QString& uid) { /* ... */ });
```

Czytnik (ESP32-C6) ma na każdym komputerze ten sam identyfikator USB: **303A:1001** (Espressif),
więc port znajduje się sam – na macOS, Windowsie i Linuksie, w dowolnym gnieździe USB.
W `config.txt` domyślnie jest `port_czytnika=auto`; wpisanie konkretnego portu (np. `COM5`) wyłącza wykrywanie.

Otwarcie portu restartuje ESP – czytnik jest gotowy po sygnale `gotowyDoPracy` (komunikat `READY`).

## Instalacja – macOS

```bash
xcode-select --install
```

```bash
brew install cmake ninja qt
```

## Instalacja – Windows

1. **Visual Studio 2022** (Community) z zestawem **„Programowanie aplikacji klasycznych w języku C++”** – daje kompilator i CMake.
2. **Qt** – instalator ze strony qt.io (Qt Online Installer, wymaga darmowego konta Qt).
   Zaznaczyć: **Qt 6.x → MSVC 2022 64-bit** oraz **Additional Libraries → Qt Serial Port**.
3. Do zmiennej środowiskowej `PATH` dodać `C:\Qt\6.x.x\msvc2022_64\bin` (DLL-ki Qt potrzebne do uruchamiania).

## Budowanie

Z folderu `app/`:

**macOS**

```bash
cmake -S . -B build -G Ninja
```

```bash
cmake --build build
```

**Windows** (w „Developer PowerShell for VS 2022”, wersję Qt podstawić swoją)

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.x.x/msvc2022_64
```

```powershell
cmake --build build --config Debug
```

## Uruchamianie

Programy uruchamiamy z folderu `app/` – tam szukają `config.txt` i zapisują raporty.

**Test środowiska** – na nowym komputerze uruchomić jako pierwszy. Sprawdza Qt, wykrywa czytnik
i łączy się z serwerem (adres z `config.txt`, klucz z `secrets.txt`). Na końcu powinno być „Wszystko działa.”:

```bash
./build/test_srodowiska
```

**Podgląd czytnika** – sam znajduje czytnik, łączy się z nim i pokazuje status, ostatni tag,
listę odczytanych tagów i pełny log komunikatów:

```bash
./build/podglad_czytnika
```

Przy uruchamianiu nie trzymać tagu na czytniku – start restartuje ESP.
Port nie może być w tym czasie otwarty w innym programie (np. Serial Monitor w VS Code).
`--zrzut plik.png [sekundy]` – po podanym czasie zapisuje zrzut okna i kończy (np. do sprawozdania).

**Aplikacja:**

```bash
./build/wypozyczalnia
```

Na Windowsie programy są w `build\Debug\` (`test_srodowiska.exe`, `podglad_czytnika.exe`, `wypozyczalnia.exe`).

## VS Code

Rozszerzenia: **C/C++** i **CMake Tools** (oba od Microsoftu).

W `.vscode/settings.json` (każdy ma własny, nie ma go w repo):

```json
{
    "cmake.sourceDirectory": "${workspaceFolder}/app",
    "cmake.buildDirectory": "${workspaceFolder}/app/build",
    "C_Cpp.default.compileCommands": "${workspaceFolder}/app/build/compile_commands.json",
    "C_Cpp.debugShortcut": false
}
```

Podpowiedzi biorą ścieżki do Qt z `build/compile_commands.json`, który CMake tworzy przy konfiguracji.
`C_Cpp.debugShortcut: false` ukrywa przycisk ▷ „Run C/C++ File” – kompiluje on pojedynczy plik bez Qt
i zawsze kończy się błędem. Budujemy i uruchamiamy przez CMake (terminal albo zadania).
