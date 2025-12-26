cmake_minimum_required(VERSION 3.16)
project(Weihnachtsgaudi VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets)

add_executable(Weihnachtsgaudi
    src/main.cpp
    src/Board.cpp
    src/GameSettings.cpp
    src/OptionsOverlay.cpp
    src/PauseOverlay.cpp
)

target_include_directories(Weihnachtsgaudi PRIVATE src)

target_link_libraries(Weihnachtsgaudi PRIVATE Qt5::Widgets)

install(TARGETS Weihnachtsgaudi RUNTIME DESTINATION bin)

set(CPACK_PACKAGE_NAME "weihnachtsgaudi")
set(CPACK_PACKAGE_VENDOR "Grubmühle Entertainment")
set(CPACK_PACKAGE_CONTACT "Grubmühle Entertainment")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Festliche Zweispieler-Snake-Variante mit Powerups und Rundenverwaltung.")
set(CPACK_DEBIAN_PACKAGE_SECTION "games")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Grubmühle Entertainment")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt5widgets5, libqt5gui5, libqt5core5a")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "DEB")

include(CPack)
