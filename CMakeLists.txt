cmake_minimum_required(VERSION 3.20)

# The version is set in version.h, so code and CMake can't disagree
file(STRINGS include/psynet_ui/version.h version_lines REGEX "^#define PSYNET_UI_VERSION_(MAJOR|MINOR|PATCH) [0-9]+$")
string(REGEX REPLACE "[^0-9;]" "" version_numbers "${version_lines}")
string(REPLACE ";" "." psynet_ui_version "${version_numbers}")

project(psynet_ui VERSION ${psynet_ui_version} LANGUAGES CXX)

if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(top_level ON)
else()
    set(top_level OFF)
endif()

option(PSYNET_UI_BUILD_TESTS "Build the tests" ${top_level})
option(PSYNET_UI_BUILD_TOOLS "Build developer tools such as the sample renderer" ${top_level})
option(PSYNET_UI_WERROR "Treat warnings as errors" OFF)
set(PSYNET_UI_EXPECT_BITS "" CACHE STRING "Stop unless the build is 32 or 64 bits. CI sets it")

if (PSYNET_UI_EXPECT_BITS)
    math(EXPR bits "${CMAKE_SIZEOF_VOID_P} * 8")
    if (NOT bits EQUAL PSYNET_UI_EXPECT_BITS)
        message(FATAL_ERROR "This is a ${bits}-bit build, not ${PSYNET_UI_EXPECT_BITS}-bit")
    endif()
endif()

# Warnings for this project's own code. Games that include it keep their own settings
add_library(psynet_ui_warnings INTERFACE)
if (MSVC)
    target_compile_options(psynet_ui_warnings INTERFACE /W4 /permissive- /utf-8 $<$<BOOL:${PSYNET_UI_WERROR}>:/WX>)
else()
    target_compile_options(psynet_ui_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion $<$<BOOL:${PSYNET_UI_WERROR}>:-Werror>)
endif()

# The core has no graphics, window or game code. See docs/architecture.md
add_library(psynet_ui_core STATIC
    include/psynet_ui/clipboard.h
    include/psynet_ui/draw_list.h
    include/psynet_ui/hud_layout.h
    include/psynet_ui/layout.h
    include/psynet_ui/mode_hud_types.h
    include/psynet_ui/overlay_mouse.h
    include/psynet_ui/pad_input.h
    include/psynet_ui/screen_keyboard.h
    include/psynet_ui/theme.h
    include/psynet_ui/triangle_recorder.h
    include/psynet_ui/ui_scale.h
    include/psynet_ui/version.h
    src/core/clipboard.cpp
    src/core/draw_list.cpp
    src/core/json_mini.h
    src/core/layout.cpp
    src/core/theme.cpp
    src/core/theme_defaults.cpp
    src/core/triangle_recorder.cpp
    src/core/version.cpp)
add_library(psynet_ui::core ALIAS psynet_ui_core)
target_include_directories(psynet_ui_core PUBLIC include)
target_compile_features(psynet_ui_core PUBLIC cxx_std_17)
set_target_properties(psynet_ui_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_link_libraries(psynet_ui_core PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)

if (PSYNET_UI_BUILD_TOOLS)
    add_executable(psynet_ui_render_samples tools/render_samples.cpp)
    target_link_libraries(psynet_ui_render_samples PRIVATE psynet_ui::core psynet_ui_warnings)
    set_target_properties(psynet_ui_render_samples PROPERTIES CXX_EXTENSIONS OFF)
endif()

if (PSYNET_UI_BUILD_TESTS)
    enable_testing()
    foreach (name IN ITEMS
        test_version
        test_ui_scale
        test_hud_types_and_layout
        test_input_primitives
        test_triangle_recorder
        test_theme
        test_layout_and_draw_list)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE psynet_ui::core psynet_ui_warnings)
        set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
    target_compile_definitions(test_version PRIVATE PSYNET_UI_CMAKE_VERSION="${PROJECT_VERSION}")
    target_compile_definitions(test_theme PRIVATE PSYNET_UI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_layout_and_draw_list PRIVATE PSYNET_UI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
endif()
