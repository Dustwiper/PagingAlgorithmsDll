cmake_minimum_required(VERSION 3.21)
project(PagingClientIntegrationTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Test)
add_executable(PagingClientIntegrationTests
    integration_tests.cpp
    ../network/paging_client.h ../network/paging_client.cpp
    ../models/simulation_models.h ../models/simulation_models.cpp
    ../config/connection_config.h ../config/connection_config.cpp)
target_include_directories(PagingClientIntegrationTests PRIVATE ..)
target_link_libraries(PagingClientIntegrationTests PRIVATE Qt6::Core Qt6::Network Qt6::Test)
enable_testing()
add_test(NAME PagingClientIntegrationTests COMMAND PagingClientIntegrationTests)
