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
#   Test       – testy jednostkowe (Qt Test)
# ---------------------------------------------------------------------------
find_package(Qt6 REQUIRED COMPONENTS Widgets SerialPort Network Test)
qt_standard_project_setup()   # m.in. AUTOMOC – obsługa sygnałów i slotów

set(QT_BIBLIOTEKI Qt6::Widgets Qt6::SerialPort Qt6::Network)

# ---------------------------------------------------------------------------
# Aplikacja – wszystkie pliki z folderu src/ (nowe pliki dodają się same).
# Wszystko poza main.cpp to biblioteka "rdzen" – korzysta z niej aplikacja i testy.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE ZRODLA CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(FILTER ZRODLA EXCLUDE REGEX "/src/main\\.cpp$")

add_library(rdzen STATIC ${ZRODLA})
target_include_directories(rdzen PUBLIC src)
target_link_libraries(rdzen PUBLIC ${QT_BIBLIOTEKI})
# Sejf systemu na klucz do danych (src/dane/sejf_kluczy.cpp); macOS nie potrzebuje niczego więcej
if(WIN32)
    target_link_libraries(rdzen PUBLIC crypt32)
elseif(NOT APPLE)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_link_libraries(rdzen PUBLIC Qt6::DBus)
endif()

add_executable(wypozyczalnia src/main.cpp)
target_link_libraries(wypozyczalnia PRIVATE rdzen)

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

# ---------------------------------------------------------------------------
# Testy jednostkowe (Qt Test) – folder testy/, uruchamianie: ctest --test-dir build
# Każdy test pracuje na kopii danych w folderze tymczasowym – nie rusza app/dane/.
# testy/dane/ – stałe, małe dane testów; dane_przykladowe/ można zmieniać bez psucia testów.
# ---------------------------------------------------------------------------
enable_testing()
set(TESTY test_ceny test_pliki test_wypozyczalnia test_sync test_oddzialy test_rezerwacje test_szyfrowanie test_zaplecze test_okna test_symulacja)
foreach(test ${TESTY})
    add_executable(${test} testy/${test}.cpp)
    target_link_libraries(${test} PRIVATE rdzen Qt6::Test)
    target_compile_definitions(${test} PRIVATE
        DANE_PRZYKLADOWE="${CMAKE_CURRENT_SOURCE_DIR}/dane_przykladowe"
        DANE_TESTOWE="${CMAKE_CURRENT_SOURCE_DIR}/testy/dane")
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()

set(CELE rdzen wypozyczalnia test_srodowiska podglad_czytnika ${TESTY})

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

# ---------------------------------------------------------------------------
# Strona WWW z dostępnością sprzętu (folder www/) – osobny program, korzysta z biblioteki rdzen
# ---------------------------------------------------------------------------
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../www" www)
