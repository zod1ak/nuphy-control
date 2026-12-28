cmake_minimum_required(VERSION 3.21)
project(nuphy-control LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB nuphy-control_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM nuphy-control_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(nuphy-control_core STATIC ${nuphy-control_sources})
target_include_directories(nuphy-control_core PUBLIC src)
target_link_libraries(nuphy-control_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(nuphy-control_core PUBLIC -Wall -Wextra)

add_executable(nuphy-control src/main.cpp src/resources.qrc)
target_link_libraries(nuphy-control PRIVATE nuphy-control_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(nuphy-control_tests tests/nuphy-control_tests.cpp src/resources.qrc)
target_link_libraries(nuphy-control_tests PRIVATE nuphy-control_core Qt6::Test)
add_test(NAME nuphy-control_tests COMMAND nuphy-control_tests)
set_tests_properties(nuphy-control_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS nuphy-control RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/nuphy-control.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/nuphy-control.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE LICENSE.air96 DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nuphy-control)
