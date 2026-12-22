# Strona WWW z dostępnością sprzętu – budowana razem z aplikacją (dołącza ją app/CMakeLists.txt).
# Uruchamianie z folderu app/: ./build/www/strona_www

add_library(www_rdzen STATIC serwer_www.h serwer_www.cpp)
target_include_directories(www_rdzen PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(www_rdzen PUBLIC Qt6::Network)

add_executable(strona_www main.cpp)
qt_add_resources(strona_www strona PREFIX "/" BASE strona FILES strona/index.html)
target_link_libraries(strona_www PRIVATE www_rdzen rdzen)

add_executable(test_www test_www.cpp)
target_link_libraries(test_www PRIVATE www_rdzen Qt6::Test)
add_test(NAME test_www COMMAND test_www)

foreach(cel www_rdzen strona_www test_www)
    if(MSVC)
        target_compile_options(${cel} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${cel} PRIVATE -Wall -Wextra)
    endif()
endforeach()
