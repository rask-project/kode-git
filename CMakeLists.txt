cmake_minimum_required(VERSION 3.21)

project(kode-plugin-template VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Qml Quick Test)
qt_standard_project_setup(REQUIRES 6.12)

# Kode's SDK: KodeSdk_DIR its release's lib/cmake/KodeSdk (tools/fetch-sdk.sh),
# or a Kode build's sdk/.
find_package(KodeSdk 1.1 REQUIRED)

# What the tests reach without Kode.
add_library(sortlines_core STATIC src/Sorting.h src/Sorting.cpp)
target_include_directories(sortlines_core PUBLIC src)
target_link_libraries(sortlines_core PUBLIC Qt6::Core)
set_target_properties(sortlines_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Laid out in build/plugin as Kode loads it (kode --plugin-folder build/plugin);
# package-plugin makes its zip.
kode_add_plugin(kodeplugin_sortlines
    MANIFEST kode-plugin.json
    QML_FILES qml/Service.qml
    SOURCES src/Lines.h src/Lines.cpp
)
target_link_libraries(kodeplugin_sortlines PRIVATE sortlines_core)

foreach(target sortlines_core kodeplugin_sortlines)
    target_compile_options(${target} PRIVATE -fno-exceptions -Wall -Wextra)
endforeach()

enable_testing()
add_subdirectory(tests)
