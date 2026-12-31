cmake_minimum_required(VERSION 3.21)
project(wiremoon LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
# Curve25519, to show the public key that belongs to a private one.
find_package(OpenSSL REQUIRED COMPONENTS Crypto)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB wiremoon_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM wiremoon_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(wiremoon_core STATIC ${wiremoon_sources})
target_include_directories(wiremoon_core PUBLIC src)
target_link_libraries(wiremoon_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus OpenSSL::Crypto)
target_compile_options(wiremoon_core PUBLIC -Wall -Wextra)

add_executable(wiremoon src/main.cpp src/resources.qrc)
target_link_libraries(wiremoon PRIVATE wiremoon_core)

# The window's tests load the real Main.qml, so they carry the resources too.
# Three binaries, so `bin/test -j3` runs them side by side.
enable_testing()
foreach(name wiremoon_tests tunnel_tests window_tests)
  add_executable(${name} tests/${name}.cpp src/resources.qrc)
  target_link_libraries(${name} PRIVATE wiremoon_core Qt6::Test)
  add_test(NAME ${name} COMMAND ${name})
  set_tests_properties(${name} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen TIMEOUT 60)
endforeach()

# Adds, changes and deletes a throwaway tunnel in the real NetworkManager, so
# it is only built and run by name, never by ctest.
add_executable(live_check EXCLUDE_FROM_ALL tests/live_check.cpp)
target_link_libraries(live_check PRIVATE wiremoon_core Qt6::Test)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS wiremoon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/wiremoon.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/wiremoon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/wiremoon)
