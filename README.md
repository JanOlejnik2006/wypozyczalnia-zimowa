# Wypożyczalnia sprzętu sportowego

Projekt zaliczeniowy z programowania obiektowego w C++ – sieć wypożyczalni sprzętu zimowego.
Autorzy: Jan Olejnik, Mateusz Mazur.

| Folder | Zawartość |
|---|---|
| `app/` | aplikacja (C++17, Qt 6) |
| `czytnik/` | czytnik NFC: program na ESP32-C6 i obudowa |
| `db/` | baza na serwerze (Supabase) – dodatek |

## Budowanie

Potrzebne: CMake i Qt 6 z modułem Qt Serial Port.
macOS: `brew install cmake ninja qt`.
Windows: Qt z qt.io – Qt 6.x „MinGW 64-bit” + Qt Serial Port, w Build Tools: MinGW, CMake, Ninja;
w `PATH`: `C:\Qt\6.x.x\mingw_64\bin`, `C:\Qt\Tools\mingw…_64\bin`, `C:\Qt\Tools\CMake_64\bin`, `C:\Qt\Tools\Ninja`.

Najprościej – skrypt, który sam znajdzie Qt, zbuduje i uruchomi aplikację:
macOS/Linux `app/odpal.sh`, Windows dwuklik na `app\odpal.cmd`.

Ręcznie, z folderu `app/` (tam też trzeba uruchamiać aplikację):

```bash
cmake -S . -B build -G Ninja && cmake --build build && ./build/wypozyczalnia
```

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.x.x/mingw_64; cmake --build build; .\build\wypozyczalnia.exe
```
