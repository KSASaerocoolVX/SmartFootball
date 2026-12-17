cmake_minimum_required(VERSION 3.16)
project(SmartFootball VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Widgets)

add_library(smartfootball_core STATIC
    src/model/Player.cpp
    src/model/Team.cpp
    src/model/LeagueRepository.cpp
    src/io/DatabaseManager.cpp
    src/io/LiveFeedFetcher.h
    src/io/LiveFeedFetcher.cpp
    src/logic/CommandParser.cpp
    src/logic/PlayerComparison.cpp
    src/logic/ScoutController.cpp
    src/logic/commands/FindCommand.cpp
    src/logic/commands/FilterCommand.cpp
    src/logic/commands/SortCommand.cpp
)
target_include_directories(smartfootball_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(smartfootball_core PUBLIC Qt5::Core)

if(WIN32)
    target_link_libraries(smartfootball_core PUBLIC wininet)
endif()

add_executable(smartfootball
    src/main.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/ComparePage.h
    src/ui/ComparePage.cpp
    src/ui/DemoData.h
    src/ui/DemoData.cpp
    src/ui/LeaguePage.h
    src/ui/LeaguePage.cpp
    src/ui/ScoutingPage.h
    src/ui/ScoutingPage.cpp
    src/ui/ShortlistPage.h
    src/ui/ShortlistPage.cpp
    src/ui/FmStyle.h
    src/ui/FmStyle.cpp
    src/ui/PlayerProfileWidget.h
    src/ui/PlayerProfileWidget.cpp
    src/ui/FmAnalyticsWidget.h
    src/ui/FmAnalyticsWidget.cpp
    src/ui/PlayerProfilePage.h
    src/ui/PlayerProfilePage.cpp
)

target_link_libraries(smartfootball PRIVATE
    smartfootball_core
    Qt5::Widgets
)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/data DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 REQUIRED COMPONENTS Test)

    foreach(test_name IN ITEMS TestCommandParser TestScoutController TestPlayerComparison TestDatabaseManager)
        add_executable(${test_name} tests/${test_name}.cpp)
        target_link_libraries(${test_name} PRIVATE smartfootball_core Qt5::Test)
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()

    add_executable(TestWeek3ModelIo tests/TestModelAndIoWeek3.cpp)
    target_link_libraries(TestWeek3ModelIo PRIVATE smartfootball_core Qt5::Test)
    add_test(NAME TestWeek3ModelIo COMMAND TestWeek3ModelIo)

    set_tests_properties(TestDatabaseManager TestWeek3ModelIo
        PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
