cmake_minimum_required(VERSION 3.21)
project(maq-local-music LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# QAudioBufferOutput, used by the player bar's spectrum, arrived in Qt 6.8.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Multimedia Concurrent Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB maq-local-music_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM maq-local-music_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(maq-local-music_core STATIC ${maq-local-music_sources})
target_include_directories(maq-local-music_core PUBLIC src)
target_link_libraries(maq-local-music_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Multimedia Qt6::Concurrent)
target_compile_options(maq-local-music_core PUBLIC -Wall -Wextra)

add_executable(maq-local-music src/main.cpp src/resources.qrc)
target_link_libraries(maq-local-music PRIVATE maq-local-music_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(maq-local-music_tests tests/maq-local-music_tests.cpp src/resources.qrc)
target_link_libraries(maq-local-music_tests PRIVATE maq-local-music_core Qt6::Test)
add_test(NAME maq-local-music_tests COMMAND maq-local-music_tests)
set_tests_properties(maq-local-music_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS maq-local-music RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/maq-local-music.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/maq-local-music.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/maq-local-music)
