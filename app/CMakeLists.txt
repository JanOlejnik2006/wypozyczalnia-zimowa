cmake_minimum_required(VERSION 3.21)

project(Wypozyczalnia LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# compile_commands.json – podpowiedzi w VS Code (C/C++, clangd)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ---------------------------------------------------------------------------
# Qt 6 – jedyna biblioteka projektu (instalacja: README.md w głównym folderze)
#   Widgets    – okna aplikacji
#   SerialPort – czytnik NFC przez USB
#   Network    – serwer Supabase (HTTP + JSON)
# ---------------------------------------------------------------------------
find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort Network)
qt_standard_project_setup()   # m.in. AUTOMOC – obsługa sygnałów i slotów

set(QT_BIBLIOTEKI Qt6::Widgets Qt6::SerialPort Qt6::Network)

# ---------------------------------------------------------------------------
# Aplikacja – wszystkie pliki z folderu src/ (nowe pliki dodają się same)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE ZRODLA CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_executable(wypozyczalnia ${ZRODLA})
target_include_directories(wypozyczalnia PRIVATE src)
target_link_libraries(wypozyczalnia PRIVATE ${QT_BIBLIOTEKI})

# ---------------------------------------------------------------------------
# Narzędzia
# ---------------------------------------------------------------------------
set(CZYTNIK_ZRODLA src/polaczenie_czytnika.h src/polaczenie_czytnika.cpp)

# Test środowiska – sprawdza Qt, czytnik i połączenie z serwerem
add_executable(test_srodowiska narzedzia/test_srodowiska.cpp ${CZYTNIK_ZRODLA})
target_include_directories(test_srodowiska PRIVATE src)
target_link_libraries(test_srodowiska PRIVATE ${QT_BIBLIOTEKI})

# Podgląd czytnika – testy i debugowanie czytnika NFC
add_executable(podglad_czytnika narzedzia/podglad_czytnika.cpp ${CZYTNIK_ZRODLA})
target_include_directories(podglad_czytnika PRIVATE src)
target_link_libraries(podglad_czytnika PRIVATE ${QT_BIBLIOTEKI})

set(CELE wypozyczalnia test_srodowiska podglad_czytnika)

# Ostrzeżenia kompilatora
foreach(cel ${CELE})
    if(MSVC)
        target_compile_options(${cel} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${cel} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# Programy uruchamiane z folderu app/ – tam leżą config.txt, dane i raporty
set_property(TARGET ${CELE}
    PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
