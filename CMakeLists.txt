cmake_minimum_required(VERSION 3.21)
project(moonscape LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test ShaderTools)

find_package(LayerShellQt REQUIRED)
qt_add_big_resources(textures textures.qrc)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB moonscape_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM moonscape_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(moonscape_core STATIC ${moonscape_sources})
target_include_directories(moonscape_core PUBLIC src)
target_link_libraries(moonscape_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(moonscape_core PUBLIC -Wall -Wextra)

add_executable(moonscape src/main.cpp src/resources.qrc ${textures})
target_link_libraries(moonscape PRIVATE moonscape_core LayerShellQt::Interface)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(moonscape_tests tests/moonscape_tests.cpp src/resources.qrc ${textures})
target_link_libraries(moonscape_tests PRIVATE moonscape_core Qt6::Test)
foreach(target moonscape moonscape_tests)
  qt_add_shaders(${target} "${target}_shader" PREFIX "/" FILES src/sky.frag)
endforeach()
add_test(NAME moonscape_tests COMMAND moonscape_tests)
set_tests_properties(moonscape_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS moonscape RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/moonscape.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/moonscape.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE ASSETS.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/moonscape)
