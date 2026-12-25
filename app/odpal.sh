#!/usr/bin/env bash
# Buduje i uruchamia aplikację – macOS i Linux.
# Użycie (z dowolnego folderu): app/odpal.sh   (argumenty przechodzą do aplikacji, np. --zrzut okno.png)
#
# Qt szuka sam: macOS – Homebrew (brew install cmake ninja qt) albo ~/Qt/6.x/macos;
# Linux – ~/Qt/6.x/gcc_64 albo Qt z systemu (np. apt install qt6-base-dev libqt6serialport6-dev).

set -euo pipefail
cd "$(dirname "$0")"   # folder app/ – tu są config.txt, dane i raporty

# --- Qt ---
QT_SCIEZKA=""
if [[ "$(uname)" == "Darwin" ]] && command -v brew >/dev/null && brew --prefix qt >/dev/null 2>&1; then
    QT_SCIEZKA="$(brew --prefix qt)"
else
    zestaw="gcc_64"
    [[ "$(uname)" == "Darwin" ]] && zestaw="macos"
    QT_SCIEZKA="$(ls -d "$HOME"/Qt/6.*/"$zestaw" 2>/dev/null | sort -V | tail -1 || true)"
fi

# --- Konfiguracja stanowiska ---
if [[ ! -f config.txt ]]; then
    cp config.example.txt config.txt
    echo "Utworzono config.txt z config.example.txt"
fi

# --- Budowanie ---
if [[ ! -f build/CMakeCache.txt ]]; then
    opcje=()
    command -v ninja >/dev/null && opcje+=(-G Ninja)
    [[ -n "$QT_SCIEZKA" ]] && opcje+=("-DCMAKE_PREFIX_PATH=$QT_SCIEZKA")
    cmake -S . -B build "${opcje[@]}"
fi
cmake --build build --parallel 4   # bez liczby make na Linuksie kompiluje wszystko naraz i zajmuje całą pamięć

echo "Start aplikacji…"
exec ./build/wypozyczalnia "$@"
