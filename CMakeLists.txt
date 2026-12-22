cmake_minimum_required(VERSION 3.21)
project(HARBY_PES17_STUDIO VERSION 0.6.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Sql)

add_library(harby STATIC
    core/Workspace.cpp core/Csv.cpp core/Scanner.cpp
    app/MainWindow.cpp app/PlayersPage.cpp app/TeamsPage.cpp app/ScannerPage.cpp
    app/MainWindow.h app/PlayersPage.h app/TeamsPage.h app/ScannerPage.h)
target_include_directories(harby PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(harby PUBLIC Qt6::Widgets Qt6::Sql)
if(MSVC)
    target_compile_options(harby PUBLIC /W4 /permissive- /utf-8)
else()
    target_compile_options(harby PUBLIC -Wall -Wextra)
endif()

add_executable(HarbyPES17Studio app/main.cpp)
target_link_libraries(HarbyPES17Studio PRIVATE harby)
set_target_properties(HarbyPES17Studio PROPERTIES WIN32_EXECUTABLE TRUE)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(harby_tests tests/tests.cpp)
    target_link_libraries(harby_tests PRIVATE harby Qt6::Test)
    add_test(NAME harby_tests COMMAND harby_tests)
    set_tests_properties(harby_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()
