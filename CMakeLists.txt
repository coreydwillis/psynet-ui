cmake_minimum_required(VERSION 3.20)

# The version is set in version.h, so code and CMake can't disagree
file(STRINGS include/psynet_ui/version.h version_lines REGEX "^#define PSYNET_UI_VERSION_(MAJOR|MINOR|PATCH) [0-9]+$")
string(REGEX REPLACE "[^0-9;]" "" version_numbers "${version_lines}")
string(REPLACE ";" "." psynet_ui_version "${version_numbers}")

project(psynet_ui VERSION ${psynet_ui_version} LANGUAGES C CXX)

if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(top_level ON)
else()
    set(top_level OFF)
endif()

option(PSYNET_UI_BUILD_TESTS "Build the tests" ${top_level})
option(PSYNET_UI_BUILD_TOOLS "Build developer tools such as the sample renderer" ${top_level})
option(PSYNET_UI_BUILD_DIRECTORY "Build the optional psynet_directory networking library" ON)
option(PSYNET_UI_BUILD_GL21 "Build the optional OpenGL 2.1 backend library" ON)
option(PSYNET_UI_BUILD_D3D9 "Build the optional Direct3D 9 backend library" ON)
option(PSYNET_UI_BUNDLE_FONT "Embed the bundled SIL OFL font into psynet_ui_core" ON)
option(PSYNET_UI_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(PSYNET_UI_WERROR "Treat warnings as errors" OFF)
option(PSYNET_UI_TEST_SYSTEM_CLIPBOARD "Also test the real clipboard, which replaces what's on it" OFF)
set(PSYNET_UI_EXPECT_BITS "" CACHE STRING "Stop unless the build is 32 or 64 bits. CI sets it")

if (PSYNET_UI_EXPECT_BITS)
    math(EXPR bits "${CMAKE_SIZEOF_VOID_P} * 8")
    if (NOT bits EQUAL PSYNET_UI_EXPECT_BITS)
        message(FATAL_ERROR "This is a ${bits}-bit build, not ${PSYNET_UI_EXPECT_BITS}-bit")
    endif()
    if (CMAKE_C_SIZEOF_VOID_P)
        math(EXPR c_bits "${CMAKE_C_SIZEOF_VOID_P} * 8")
        if (NOT c_bits EQUAL PSYNET_UI_EXPECT_BITS)
            message(FATAL_ERROR "The C compiler targets ${c_bits}-bit, not ${PSYNET_UI_EXPECT_BITS}-bit")
        endif()
    endif()
endif()

if (PSYNET_UI_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# Warnings for this project's own code. Games that include it keep their own settings
add_library(psynet_ui_warnings INTERFACE)
if (MSVC)
    target_compile_options(psynet_ui_warnings INTERFACE
        /W4 /utf-8
        $<$<COMPILE_LANGUAGE:CXX>:/permissive->
        $<$<BOOL:${PSYNET_UI_WERROR}>:/WX>)
else()
    target_compile_options(psynet_ui_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
        $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
        $<$<BOOL:${PSYNET_UI_WERROR}>:-Werror>)
endif()

# The core has no graphics, window or game code. See docs/architecture.md
set(core_headers accessibility chat_console draw_list font hints host_interface host_profile_panels hosting_options hud_controller hud_layout input
    layout lobby_panels manifest mode_hud_types overlay_mouse pad_input quick_menu radial_wheel rules_viewer screen_keyboard
    session_files strings theme theme_settings triangle_handoff triangle_recorder ui_scale untrusted version)
list(TRANSFORM core_headers PREPEND include/psynet_ui/ OUTPUT_VARIABLE core_header_files)
list(TRANSFORM core_header_files APPEND .h)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(embedded_strings_cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_strings_en.cpp")
add_custom_command(
    OUTPUT "${embedded_strings_cpp}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_strings.py"
        --in "${CMAKE_CURRENT_SOURCE_DIR}/strings/en.strings.json"
        --out "${embedded_strings_cpp}"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_strings.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/strings/en.strings.json"
    COMMENT "Generating embedded English string catalog")
set_source_files_properties("${embedded_strings_cpp}" PROPERTIES GENERATED TRUE)

if (PSYNET_UI_BUNDLE_FONT)
    set(bundled_font_cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/bundled_font_data.cpp")
    add_custom_command(
        OUTPUT "${bundled_font_cpp}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_fonts.py"
            --regular "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/LiberationMono-Regular.ttf"
            --bold "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/LiberationMono-Bold.ttf"
            --name "Liberation Mono"
            --out "${bundled_font_cpp}"
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_fonts.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/LiberationMono-Regular.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/LiberationMono-Bold.ttf"
        COMMENT "Generating bundled Liberation Mono font data")
    set_source_files_properties("${bundled_font_cpp}" PROPERTIES GENERATED TRUE)
    set(bundled_font_source "${bundled_font_cpp}")
else()
    set(bundled_font_source src/core/bundled_font_stub.cpp)
endif()

add_library(psynet_ui_core STATIC
    ${core_header_files}
    ${bundled_font_source}
    ${embedded_strings_cpp}
    src/core/accessibility.cpp
    src/core/chat_console.cpp
    src/core/draw_list.cpp
    src/core/font.cpp
    src/core/hints.cpp
    src/core/host_interface.cpp
    src/core/host_profile_panels.cpp
    src/core/hosting_options.cpp
    src/core/hud_controller.cpp
    src/core/input.cpp
    src/core/json_file_util.h
    src/core/json_mini.h
    src/core/layout.cpp
    src/core/lobby_panels.cpp
    src/core/manifest.cpp
    src/core/quick_menu.cpp
    src/core/radial_wheel.cpp
    src/core/rules_viewer.cpp
    src/core/screen_keyboard.cpp
    src/core/session_files.cpp
    src/core/strings.cpp
    src/core/theme.cpp
    src/core/theme_defaults.cpp
    src/core/theme_settings.cpp
    src/core/triangle_handoff.cpp
    src/core/triangle_recorder.cpp
    src/core/untrusted.cpp
    src/core/version.cpp)
add_library(psynet_ui::core ALIAS psynet_ui_core)
target_include_directories(psynet_ui_core PUBLIC include)
target_include_directories(psynet_ui_core SYSTEM PRIVATE third_party/stb)
target_compile_features(psynet_ui_core PUBLIC cxx_std_17)
set_target_properties(psynet_ui_core PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_link_libraries(psynet_ui_core PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)

# Stable C ABI (static and shared) plus header-only C++17 wrapper.
add_library(psynet_ui_c_static STATIC include/psynet_ui/c_api.h src/c_api/c_api.cpp)
add_library(psynet_ui::c_static ALIAS psynet_ui_c_static)
target_include_directories(psynet_ui_c_static PUBLIC include)
target_compile_features(psynet_ui_c_static PRIVATE cxx_std_17)
set_target_properties(psynet_ui_c_static PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_link_libraries(psynet_ui_c_static PRIVATE psynet_ui::core $<BUILD_INTERFACE:psynet_ui_warnings>)

add_library(psynet_ui_c_shared SHARED include/psynet_ui/c_api.h src/c_api/c_api.cpp)
add_library(psynet_ui::c_shared ALIAS psynet_ui_c_shared)
target_include_directories(psynet_ui_c_shared PUBLIC include)
target_compile_features(psynet_ui_c_shared PRIVATE cxx_std_17)
target_compile_definitions(psynet_ui_c_shared PUBLIC PSYNET_UI_SHARED PRIVATE PSYNET_UI_EXPORTS)
set_target_properties(psynet_ui_c_shared PROPERTIES
    OUTPUT_NAME psynet_ui_c
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_link_libraries(psynet_ui_c_shared PRIVATE psynet_ui::core $<BUILD_INTERFACE:psynet_ui_warnings>)
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(psynet_ui_c_shared PRIVATE
        "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/c_api/exports.map")
    set_target_properties(psynet_ui_c_shared PROPERTIES
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/c_api/exports.map")
elseif (APPLE)
    target_link_options(psynet_ui_c_shared PRIVATE
        "LINKER:-exported_symbol,_psynet_ui_*")
endif()

add_library(psynet_ui_c_cpp INTERFACE)
add_library(psynet_ui::c_cpp ALIAS psynet_ui_c_cpp)
target_include_directories(psynet_ui_c_cpp INTERFACE include)
target_compile_features(psynet_ui_c_cpp INTERFACE cxx_std_17)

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

# Optional networking library for room listing, lookup, ping, and menu presence.
# Kept strictly separate from psynet_ui::core so the core has zero sockets.
if (PSYNET_UI_BUILD_DIRECTORY)
    find_package(Threads REQUIRED)
    set(dir_headers
        include/psynet_directory/directory.h
        include/psynet_directory/directory_c_api.h
        include/psynet_directory/protocol.h)
    set(dir_sources
        src/directory/directory.cpp
        src/directory/directory_c_api.cpp
        src/directory/protocol.cpp
        src/directory/udp_socket.cpp
        src/directory/udp_socket.h)

    add_library(psynet_directory_static STATIC ${dir_headers} ${dir_sources})
    add_library(psynet_ui::directory_static ALIAS psynet_directory_static)
    target_include_directories(psynet_directory_static PUBLIC include PRIVATE src/directory)
    target_compile_features(psynet_directory_static PUBLIC cxx_std_17)
    set_target_properties(psynet_directory_static PROPERTIES
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(psynet_directory_static
        PUBLIC psynet_ui::core
        PRIVATE Threads::Threads $<BUILD_INTERFACE:psynet_ui_warnings>)
    if (WIN32)
        target_link_libraries(psynet_directory_static PRIVATE ws2_32)
    endif()

    add_library(psynet_directory_shared SHARED ${dir_headers} ${dir_sources})
    add_library(psynet_ui::directory_shared ALIAS psynet_directory_shared)
    target_include_directories(psynet_directory_shared PUBLIC include PRIVATE src/directory)
    target_compile_features(psynet_directory_shared PUBLIC cxx_std_17)
    target_compile_definitions(psynet_directory_shared PUBLIC PSYNET_DIR_SHARED PRIVATE PSYNET_DIR_EXPORTS)
    set_target_properties(psynet_directory_shared PROPERTIES
        OUTPUT_NAME psynet_directory
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(psynet_directory_shared
        PRIVATE psynet_ui::core Threads::Threads $<BUILD_INTERFACE:psynet_ui_warnings>)
    if (WIN32)
        target_link_libraries(psynet_directory_shared PRIVATE ws2_32)
    elseif (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(psynet_directory_shared PRIVATE
            "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/directory/exports.map")
        set_target_properties(psynet_directory_shared PROPERTIES
            LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/directory/exports.map")
    elseif (APPLE)
        target_link_options(psynet_directory_shared PRIVATE
            "LINKER:-exported_symbol,_psynet_dir_*")
    endif()

    if (PSYNET_UI_BUILD_TOOLS)
        add_executable(psynet_directory_probe tools/directory_probe.cpp)
        target_link_libraries(psynet_directory_probe PRIVATE psynet_ui::directory_static psynet_ui_warnings)
        set_target_properties(psynet_directory_probe PROPERTIES CXX_EXTENSIONS OFF)
    endif()
endif()

# Optional zero-dependency OpenGL 2.1 backend. Kept strictly separate from psynet_ui::core.
if (PSYNET_UI_BUILD_GL21)
    add_library(psynet_ui_gl21 STATIC
        include/psynet_ui/gl21_backend.h
        src/backends/gl21_backend.cpp)
    add_library(psynet_ui::gl21 ALIAS psynet_ui_gl21)
    target_include_directories(psynet_ui_gl21 PUBLIC include)
    target_compile_features(psynet_ui_gl21 PUBLIC cxx_std_17)
    set_target_properties(psynet_ui_gl21 PROPERTIES
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(psynet_ui_gl21
        PUBLIC psynet_ui::core
        PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)
    if (UNIX)
        target_link_libraries(psynet_ui_gl21 PRIVATE ${CMAKE_DL_LIBS})
    endif()
endif()

# Optional Direct3D 9 backend built on TriangleHandoff. Uses an abstract adapter so
# tests run on all three OSes with zero D3D9 SDK header requirement in core.
if (PSYNET_UI_BUILD_D3D9)
    add_library(psynet_ui_d3d9 STATIC
        include/psynet_ui/d3d9_backend.h
        src/backends/d3d9_backend.cpp)
    add_library(psynet_ui::d3d9 ALIAS psynet_ui_d3d9)
    target_include_directories(psynet_ui_d3d9 PUBLIC include)
    target_compile_features(psynet_ui_d3d9 PUBLIC cxx_std_17)
    set_target_properties(psynet_ui_d3d9 PROPERTIES
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
        C_VISIBILITY_PRESET hidden
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_link_libraries(psynet_ui_d3d9
        PUBLIC psynet_ui::core
        PRIVATE $<BUILD_INTERFACE:psynet_ui_warnings>)
endif()

if (PSYNET_UI_BUILD_TOOLS)
    add_executable(psynet_ui_render_samples tools/render_samples.cpp)
    target_link_libraries(psynet_ui_render_samples PRIVATE psynet_ui::core psynet_ui_warnings)
    set_target_properties(psynet_ui_render_samples PROPERTIES CXX_EXTENSIONS OFF)

    add_executable(psynet_ui_showcase tools/showcase.cpp)
    target_link_libraries(psynet_ui_showcase PRIVATE psynet_ui::core psynet_ui_warnings)
    set_target_properties(psynet_ui_showcase PROPERTIES CXX_EXTENSIONS OFF)
endif()

if (PSYNET_UI_BUILD_TESTS)
    enable_testing()
    set(tests
        test_accessibility
        test_chat_and_hud
        test_font
        test_host_interface
        test_host_profile_panels
        test_hosting_options
        test_hud_layout
        test_input_and_hints
        test_layout_and_draw_list
        test_lobby_panels
        test_manifest
        test_message_kinds
        test_mode_hud_types
        test_overlay_mouse
        test_pad_input
        test_quick_menu_and_rules
        test_radial_wheel_and_single_player
        test_screen_keyboard
        test_session_files
        test_strings
        test_theme
        test_theme_settings
        test_triangle_handoff
        test_triangle_recorder
        test_ui_scale
        test_untrusted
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
    foreach (name IN ITEMS test_accessibility test_chat_and_hud test_font test_host_profile_panels test_hosting_options test_layout_and_draw_list test_lobby_panels test_manifest test_quick_menu_and_rules test_radial_wheel_and_single_player test_session_files test_strings test_theme test_theme_settings test_untrusted)
        target_compile_definitions(${name} PRIVATE PSYNET_UI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endforeach()
    target_include_directories(test_lobby_panels PRIVATE "${CMAKE_SOURCE_DIR}/src/core")
    target_include_directories(test_untrusted PRIVATE "${CMAKE_SOURCE_DIR}/src/core")
    foreach (name IN ITEMS test_clipboard test_system_clipboard)
        if (TARGET ${name})
            target_link_libraries(${name} PRIVATE psynet_ui::clipboard)
        endif()
    endforeach()

    add_executable(psynet_ui_fuzz_parsers tests/fuzz_parsers.cpp)
    target_link_libraries(psynet_ui_fuzz_parsers PRIVATE psynet_ui::core psynet_ui_warnings)
    set_target_properties(psynet_ui_fuzz_parsers PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME test_fuzz_parsers COMMAND psynet_ui_fuzz_parsers --iterations 2000)

    # Pure C99 / MSVC C tests against both static and shared C ABI libraries.
    add_executable(test_c_api tests/test_c_api.c)
    set_target_properties(test_c_api PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(test_c_api PRIVATE psynet_ui::c_static psynet_ui_warnings)
    if (PSYNET_UI_EXPECT_BITS)
        target_compile_definitions(test_c_api PRIVATE PSYNET_UI_TEST_EXPECT_BITS=${PSYNET_UI_EXPECT_BITS})
    endif()
    add_test(NAME test_c_api COMMAND test_c_api)

    add_executable(test_c_api_shared tests/test_c_api.c)
    set_target_properties(test_c_api_shared PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(test_c_api_shared PRIVATE psynet_ui::c_shared psynet_ui_warnings)
    if (PSYNET_UI_EXPECT_BITS)
        target_compile_definitions(test_c_api_shared PRIVATE PSYNET_UI_TEST_EXPECT_BITS=${PSYNET_UI_EXPECT_BITS})
    endif()
    if (WIN32)
        add_custom_command(TARGET test_c_api_shared POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:psynet_ui_c_shared>
                $<TARGET_FILE_DIR:test_c_api_shared>)
    endif()
    add_test(NAME test_c_api_shared COMMAND test_c_api_shared)

    # Header-only C++17 wrapper linked strictly to the shared C ABI (no psynet_ui::core).
    add_executable(test_c_api_cpp tests/test_c_api_cpp.cpp)
    set_target_properties(test_c_api_cpp PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(test_c_api_cpp PRIVATE psynet_ui::c_shared psynet_ui::c_cpp psynet_ui_warnings)
    if (WIN32)
        add_custom_command(TARGET test_c_api_cpp POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:psynet_ui_c_shared>
                $<TARGET_FILE_DIR:test_c_api_cpp>)
    endif()
    add_test(NAME test_c_api_cpp COMMAND test_c_api_cpp)

    if (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR APPLE)
        find_package(Python3 COMPONENTS Interpreter)
        if (Python3_FOUND)
            add_test(NAME test_c_abi_exports
                COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_shared_exports.py
                    $<TARGET_FILE:psynet_ui_c_shared>)
        endif()
    endif()

    if (PSYNET_UI_BUILD_DIRECTORY)
        add_executable(test_directory_protocol tests/test_directory_protocol.cpp)
        target_link_libraries(test_directory_protocol PRIVATE psynet_ui::directory_static psynet_ui_warnings)
        target_include_directories(test_directory_protocol PRIVATE "${CMAKE_SOURCE_DIR}/src/core")
        target_compile_definitions(test_directory_protocol PRIVATE PSYNET_UI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        set_target_properties(test_directory_protocol PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME test_directory_protocol COMMAND test_directory_protocol)

        add_executable(test_directory_c_api tests/test_directory_c_api.c)
        set_target_properties(test_directory_c_api PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
        target_link_libraries(test_directory_c_api PRIVATE psynet_ui::directory_static psynet_ui_warnings)
        add_test(NAME test_directory_c_api COMMAND test_directory_c_api)
    endif()

    if (PSYNET_UI_BUILD_GL21)
        add_executable(test_gl21_backend tests/test_gl21_backend.cpp)
        target_link_libraries(test_gl21_backend PRIVATE psynet_ui::gl21 psynet_ui_warnings)
        set_target_properties(test_gl21_backend PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME test_gl21_backend COMMAND test_gl21_backend)

        if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_executable(test_gl21_mesa tests/test_gl21_mesa.cpp)
            target_link_libraries(test_gl21_mesa PRIVATE psynet_ui::gl21 ${CMAKE_DL_LIBS} psynet_ui_warnings)
            set_target_properties(test_gl21_mesa PROPERTIES CXX_EXTENSIONS OFF)
            add_test(NAME test_gl21_mesa COMMAND test_gl21_mesa)
        endif()
    endif()

    if (PSYNET_UI_BUILD_D3D9)
        add_executable(test_d3d9_backend tests/test_d3d9_backend.cpp)
        target_link_libraries(test_d3d9_backend PRIVATE psynet_ui::d3d9 psynet_ui_warnings)
        set_target_properties(test_d3d9_backend PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME test_d3d9_backend COMMAND test_d3d9_backend)
    endif()

    if (PSYNET_UI_BUILD_GL21 AND PSYNET_UI_BUILD_D3D9)
        add_executable(test_backend_parity tests/test_backend_parity.cpp)
        target_link_libraries(test_backend_parity PRIVATE psynet_ui::gl21 psynet_ui::d3d9 psynet_ui_warnings)
        set_target_properties(test_backend_parity PROPERTIES CXX_EXTENSIONS OFF)
        add_test(NAME test_backend_parity COMMAND test_backend_parity)
    endif()

    add_executable(test_perf_and_budget tests/test_perf_and_budget.cpp)
    target_link_libraries(test_perf_and_budget PRIVATE psynet_ui::core psynet_ui_warnings)
    if (PSYNET_UI_SANITIZERS)
        target_compile_definitions(test_perf_and_budget PRIVATE PSYNET_UI_DISABLE_NEW_COUNTER=1)
    endif()
    set_target_properties(test_perf_and_budget PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME test_perf_and_budget COMMAND test_perf_and_budget)

    if (PSYNET_UI_BUILD_TOOLS)
        add_test(NAME test_showcase
            COMMAND psynet_ui_showcase --scene all --simulate-stress --device controller --scale 150
                --write-status "${CMAKE_CURRENT_BINARY_DIR}/showcase-status.json")
    endif()

    # Each header has to compile by itself, whatever was included before it
    add_library(header_check OBJECT)
    foreach (name IN LISTS core_headers ITEMS c_api c_api_cpp clipboard d3d9_backend gl21_backend pad_platform_helpers)
        file(CONFIGURE OUTPUT header_check/${name}.cpp CONTENT "#include \"psynet_ui/${name}.h\"\n" @ONLY)
        target_sources(header_check PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/header_check/${name}.cpp")
    endforeach()
    target_link_libraries(header_check PRIVATE psynet_ui::core psynet_ui_warnings)

    add_library(header_check_c OBJECT)
    file(CONFIGURE OUTPUT header_check/c_api.c CONTENT "#include \"psynet_ui/c_api.h\"\n" @ONLY)
    target_sources(header_check_c PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/header_check/c_api.c")
    set_target_properties(header_check_c PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_include_directories(header_check_c PRIVATE include)
    target_link_libraries(header_check_c PRIVATE psynet_ui_warnings)
endif()
