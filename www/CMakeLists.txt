# Strona WWW dla klientów – budowana razem z aplikacją (dołącza ją app/CMakeLists.txt).
# Uruchamianie z folderu app/: ./build/www/strona_www

add_library(www_rdzen STATIC
    baza.h baza.cpp
    blokada.h blokada.cpp
    konta.h konta.cpp
    mapa.h mapa.cpp
    passkey.h passkey.cpp
    poczta.h poczta.cpp
    podpis.h podpis.cpp
    rezerwacje.h rezerwacje.cpp
    serwer_www.h serwer_www.cpp
    stany.h stany.cpp
    strony.h strony.cpp
    zapytanie.h zapytanie.cpp
)
target_include_directories(www_rdzen PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(www_rdzen PUBLIC rdzen Qt6::Network)

# Logowanie kluczem dostępu (passkey) sprawdza podpisy przez OpenSSL; bez niego reszta strony działa tak samo
if(NOT WIN32)
    find_package(OpenSSL 3 QUIET)
endif()
if(TARGET OpenSSL::Crypto)
    target_compile_definitions(www_rdzen PUBLIC Z_OPENSSL)
    target_link_libraries(www_rdzen PUBLIC OpenSSL::Crypto)
else()
    message(STATUS "Bez OpenSSL 3: strona nie będzie miała logowania kluczem dostępu")
endif()

# Pliki strony (HTML, CSS, JavaScript, rysunki) są wbudowane w program
file(GLOB PLIKI_STRONY CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} strona/*)

add_executable(strona_www main.cpp)
qt_add_resources(strona_www strona PREFIX "/" FILES ${PLIKI_STRONY})
target_link_libraries(strona_www PRIVATE www_rdzen)

add_executable(test_www test_www.cpp)
qt_add_resources(test_www strona_test PREFIX "/" FILES ${PLIKI_STRONY})
target_link_libraries(test_www PRIVATE www_rdzen Qt6::Test)
add_test(NAME test_www COMMAND test_www)

foreach(cel www_rdzen strona_www test_www)
    if(MSVC)
        target_compile_options(${cel} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${cel} PRIVATE -Wall -Wextra)
    endif()
endforeach()
