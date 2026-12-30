cmake_minimum_required(VERSION 3.21)
project(scapes LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test ShaderTools)

find_package(LayerShellQt REQUIRED)
find_package(HDF5 REQUIRED COMPONENTS C HL)


# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB scapes_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM scapes_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(scapes_core STATIC ${scapes_sources})
add_library(astronomy STATIC third_party/astronomy/astronomy.c)
target_include_directories(astronomy PUBLIC third_party/astronomy)
target_link_libraries(scapes_core PRIVATE astronomy)
target_include_directories(scapes_core PUBLIC src)
target_link_libraries(scapes_core PRIVATE hdf5::hdf5 hdf5::hdf5_hl)
target_link_libraries(scapes_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(scapes_core PUBLIC -Wall -Wextra)

add_executable(scapes src/main.cpp src/resources.qrc)
target_link_libraries(scapes PRIVATE scapes_core LayerShellQt::Interface)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(scapes_tests tests/scapes_tests.cpp src/resources.qrc)
target_link_libraries(scapes_tests PRIVATE scapes_core Qt6::Test)
add_test(NAME scapes_tests COMMAND scapes_tests)
set_tests_properties(scapes_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS scapes RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/scapes.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/scapes.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE scenes/moonscape/ASSETS.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/scapes)
install(FILES scenes/earthscape/ASSETS.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/scapes RENAME EARTHSCAPE.md)

# Scene packages stay beside the binary during development, and under share
# on installation. Only GLSL needs a build step.
file(GLOB_RECURSE scene_files CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR}
    scenes/*.qml scenes/*.js scenes/*.json scenes/*.jpg scenes/*.png scenes/*.frag)
foreach(file IN LISTS scene_files)
  set(output "${CMAKE_BINARY_DIR}/${file}")
  if(file MATCHES "[.]frag$")
    add_custom_command(OUTPUT "${output}.qsb"
      COMMAND Qt6::qsb --qt6 -o "${output}.qsb" "${CMAKE_SOURCE_DIR}/${file}"
      DEPENDS "${file}" scenes/shared/field.glsl scenes/shared/camera.glsl scenes/shared/sky.glsl scenes/shared/sky_uniforms.glsl VERBATIM)
    list(APPEND shaders "${output}.qsb")
  else()
    configure_file("${file}" "${output}" COPYONLY)
  endif()
endforeach()
add_custom_target(scene_packages ALL DEPENDS ${shaders})
add_dependencies(scapes scene_packages)
add_dependencies(scapes_tests scene_packages)
install(DIRECTORY "${CMAKE_BINARY_DIR}/scenes" DESTINATION ${CMAKE_INSTALL_DATADIR}/scapes)
install(DIRECTORY plugin/shiggan.scapes DESTINATION ${CMAKE_INSTALL_DATADIR}/scapes/plugins)
install(FILES third_party/astronomy/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/scapes RENAME ASTRONOMY.txt)
install(FILES scenes/shared/ASSETS.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/scapes RENAME SKY.md)
