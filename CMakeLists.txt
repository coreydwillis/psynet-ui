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
    include/psynet_ui/ui_scale.h
    include/psynet_ui/version.h
    src/core/version.cpp)
add_library(psynet_ui::core ALIAS psynet_ui_core)
target_include_directories(psynet_ui_core PUBLIC include)
target_compile_features(psynet_ui_core PUBLIC cxx_std_17)
set_target_properties(psynet_ui_core PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_link_libraries(psynet_ui_core PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)

if (PSYNET_UI_BUILD_TESTS)
    enable_testing()
    foreach (name IN ITEMS test_version test_ui_scale)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE psynet_ui::core psynet_ui_warnings)
        set_target_properties(${name} PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
    target_compile_definitions(test_version PRIVATE PSYNET_UI_CMAKE_VERSION="${PROJECT_VERSION}")
endif()
