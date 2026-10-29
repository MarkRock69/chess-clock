cmake_minimum_required(VERSION 3.16)
project(ChessClock VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(chessclock
    src/main.cpp
    src/MainWindow.cpp
    src/ClockWidget.cpp
    src/SettingsDialog.cpp
    src/Editors.cpp
    src/Storage.cpp
    src/ClockEngine.cpp
    resources.qrc
)
target_link_libraries(chessclock PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(chessclock PRIVATE /W4)
else()
    target_compile_options(chessclock PRIVATE -Wall -Wextra)
endif()

# Engine tests: plain C++, no Qt needed.  Run with:  ctest --test-dir build
enable_testing()
add_executable(engine_tests tests/engine_tests.cpp src/ClockEngine.cpp)
add_test(NAME engine_tests COMMAND engine_tests)

install(TARGETS chessclock RUNTIME DESTINATION bin)
install(FILES packaging/chessclock.desktop DESTINATION share/applications)
install(FILES packaging/chessclock.svg DESTINATION share/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION share/doc/chessclockadv RENAME copyright)

include(cmake/Packaging.cmake)
