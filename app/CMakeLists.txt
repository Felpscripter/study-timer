cmake_minimum_required(VERSION 3.16)
project(study-timer VERSION 1.8.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

set(APP_SOURCES src/main.cpp resources/app.qrc)

if(WIN32)
    # Windows: GUI subsystem (no console) + app icon
    configure_file(resources/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    list(APPEND APP_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
    qt_add_executable(study-timer WIN32 ${APP_SOURCES})
else()
    qt_add_executable(study-timer ${APP_SOURCES})
endif()

target_link_libraries(study-timer PRIVATE Qt6::Widgets Qt6::Multimedia)
if(MSVC)
    target_compile_options(study-timer PRIVATE /W4)
else()
    target_compile_options(study-timer PRIVATE -Wall -Wextra)
endif()

include(GNUInstallDirs)
install(TARGETS study-timer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX)
    install(FILES study-timer.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/study-timer.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
        RENAME study-timer.svg)
endif()
