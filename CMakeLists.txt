cmake_minimum_required(VERSION 3.16)

project(qamera VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets Multimedia MultimediaWidgets)

add_executable(qamera
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)

target_link_libraries(qamera
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::Multimedia
    Qt5::MultimediaWidgets
)

install(TARGETS qamera RUNTIME DESTINATION bin)
