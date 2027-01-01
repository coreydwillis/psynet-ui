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
option(PSYNET_UI_TEST_SYSTEM_CLIPBOARD "Also test the real clipboard, which replaces what's on it" OFF)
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
set(core_headers draw_list hints host_interface hosting_options hud_layout input layout manifest mode_hud_types
    overlay_mouse pad_input screen_keyboard session_files theme triangle_recorder ui_scale version)
list(TRANSFORM core_headers PREPEND include/psynet_ui/ OUTPUT_VARIABLE core_header_files)
list(TRANSFORM core_header_files APPEND .h)
add_library(psynet_ui_core STATIC
    ${core_header_files}
    src/core/draw_list.cpp
    src/core/hints.cpp
    src/core/host_interface.cpp
    src/core/hosting_options.cpp
    src/core/input.cpp
    src/core/json_file_util.h
    src/core/json_mini.h
    src/core/layout.cpp
    src/core/manifest.cpp
    src/core/screen_keyboard.cpp
    src/core/session_files.cpp
    src/core/theme.cpp
    src/core/theme_defaults.cpp
    src/core/triangle_recorder.cpp
    src/core/version.cpp)
add_library(psynet_ui::core ALIAS psynet_ui_core)
target_include_directories(psynet_ui_core PUBLIC include)
target_compile_features(psynet_ui_core PUBLIC cxx_std_17)
set_target_properties(psynet_ui_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_link_libraries(psynet_ui_core PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)

# Optional, for games without their own clipboard code. It calls Windows, or runs the system's clipboard tools
add_library(psynet_ui_clipboard STATIC include/psynet_ui/clipboard.h src/clipboard/clipboard.cpp)
add_library(psynet_ui::clipboard ALIAS psynet_ui_clipboard)
target_include_directories(psynet_ui_clipboard PUBLIC include)
target_compile_features(psynet_ui_clipboard PUBLIC cxx_std_17)
set_target_properties(psynet_ui_clipboard PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_link_libraries(psynet_ui_clipboard PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)
if (WIN32)
    target_compile_definitions(psynet_ui_clipboard PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(psynet_ui_clipboard PRIVATE user32)
endif()

if (PSYNET_UI_BUILD_TOOLS)
    add_executable(psynet_ui_render_samples tools/render_samples.cpp)
    target_link_libraries(psynet_ui_render_samples PRIVATE psynet_ui::core psynet_ui_warnings)
    set_target_properties(psynet_ui_render_samples PROPERTIES CXX_EXTENSIONS OFF)
endif()

if (PSYNET_UI_BUILD_TESTS)
    enable_testing()
    set(tests
        test_host_interface
        test_hosting_options
        test_hud_layout
        test_input_and_hints
        test_layout_and_draw_list
        test_manifest
        test_message_kinds
        test_mode_hud_types
        test_overlay_mouse
        test_pad_input
        test_screen_keyboard
        test_session_files
        test_theme
        test_triangle_recorder
        test_ui_scale
        test_version)
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND tests test_clipboard) # it stands in for wl-copy, so your own clipboard isn't touched
    endif()
    if (PSYNET_UI_TEST_SYSTEM_CLIPBOARD)
        list(APPEND tests test_system_clipboard)
    endif()
    foreach (name IN LISTS tests)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE psynet_ui::core psynet_ui_warnings)
        set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
    target_compile_definitions(test_version PRIVATE PSYNET_UI_CMAKE_VERSION="${PROJECT_VERSION}")
    foreach (name IN ITEMS test_hosting_options test_layout_and_draw_list test_manifest test_session_files test_theme)
        target_compile_definitions(${name} PRIVATE PSYNET_UI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endforeach()
    foreach (name IN ITEMS test_clipboard test_system_clipboard)
        if (TARGET ${name})
            target_link_libraries(${name} PRIVATE psynet_ui::clipboard)
        endif()
    endforeach()

    # Each header has to compile by itself, whatever was included before it
    add_library(header_check OBJECT)
    foreach (name IN LISTS core_headers ITEMS clipboard pad_platform_helpers)
        file(CONFIGURE OUTPUT header_check/${name}.cpp CONTENT "#include \"psynet_ui/${name}.h\"\n" @ONLY)
        target_sources(header_check PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/header_check/${name}.cpp")
    endforeach()
    target_link_libraries(header_check PRIVATE psynet_ui::core psynet_ui_warnings)
endif()
