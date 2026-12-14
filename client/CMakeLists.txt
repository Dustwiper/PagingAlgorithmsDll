cmake_minimum_required(VERSION 3.21)
project(PagingDesktopClient VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)
qt_standard_project_setup()

qt_add_executable(PagingDesktopClient
    main.cpp
    models/simulation_models.h
    models/simulation_models.cpp
    config/connection_config.h
    config/connection_config.cpp
    network/paging_client.h
    network/paging_client.cpp
    gui/mainwindow.h
    gui/mainwindow.cpp
    gui/mainwindow.ui
    gui/settings_dialog.h
    gui/settings_dialog.cpp
    gui/settings_dialog.ui
)

target_include_directories(PagingDesktopClient PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PagingDesktopClient PRIVATE Qt6::Core Qt6::Widgets Qt6::Network)
set_target_properties(PagingDesktopClient PROPERTIES WIN32_EXECUTABLE TRUE)
if(MSVC)
    target_compile_options(PagingDesktopClient PRIVATE /utf-8 /W4)
else()
    target_compile_options(PagingDesktopClient PRIVATE -Wall -Wextra -Wpedantic)
endif()
