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
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Network Qml Quick QuickControls2 Multimedia Concurrent Test)
option(MAQ_USE_XDG_DESKTOP_PORTAL "Use xdg-desktop-portal for folder selection on Linux" ON)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB maq-local-music_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM maq-local-music_sources
  ${CMAKE_SOURCE_DIR}/src/main.cpp
  ${CMAKE_SOURCE_DIR}/src/portalfilepicker.cpp
  ${CMAKE_SOURCE_DIR}/src/portalfilepicker.h
  ${CMAKE_SOURCE_DIR}/src/omarchythemeadapter.cpp
  ${CMAKE_SOURCE_DIR}/src/omarchythemeadapter.h
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND maq-local-music_sources
    ${CMAKE_SOURCE_DIR}/src/omarchythemeadapter.cpp
    ${CMAKE_SOURCE_DIR}/src/omarchythemeadapter.h
  )
  if(MAQ_USE_XDG_DESKTOP_PORTAL)
    find_package(Qt6 6.8 REQUIRED COMPONENTS DBus)
    list(APPEND maq-local-music_sources
      ${CMAKE_SOURCE_DIR}/src/portalfilepicker.cpp
      ${CMAKE_SOURCE_DIR}/src/portalfilepicker.h
    )
    set(MAQ_HAS_PORTAL_FILE_PICKER ON)
  endif()
endif()
add_library(maq-local-music_core STATIC ${maq-local-music_sources})
target_include_directories(maq-local-music_core PUBLIC src)
target_link_libraries(maq-local-music_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Concurrent)
if(MAQ_HAS_PORTAL_FILE_PICKER)
  target_link_libraries(maq-local-music_core PUBLIC Qt6::DBus)
  target_compile_definitions(maq-local-music_core PRIVATE MAQ_HAS_PORTAL_FILE_PICKER)
endif()
if(MSVC)
  target_compile_options(maq-local-music_core PUBLIC /W4)
else()
  target_compile_options(maq-local-music_core PUBLIC -Wall -Wextra)
endif()

add_executable(maq-local-music src/main.cpp src/resources.qrc)
target_link_libraries(maq-local-music PRIVATE maq-local-music_core)
if(APPLE)
  set_target_properties(maq-local-music PROPERTIES MACOSX_BUNDLE TRUE)
endif()

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(maq-local-music_tests tests/maq-local-music_tests.cpp src/resources.qrc)
target_link_libraries(maq-local-music_tests PRIVATE maq-local-music_core Qt6::Test)
add_executable(maq-local-music_fake_ffprobe tests/fake_ffprobe.cpp)
target_link_libraries(maq-local-music_fake_ffprobe PRIVATE Qt6::Core)
add_dependencies(maq-local-music_tests maq-local-music_fake_ffprobe)
add_test(NAME maq-local-music_tests COMMAND maq-local-music_tests)
set_tests_properties(maq-local-music_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS maq-local-music
  BUNDLE DESTINATION .
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/maq-local-music)
install(FILES THIRD_PARTY_NOTICES.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/maq-local-music)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  install(FILES share/maq-local-music.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES share/maq-local-music.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
