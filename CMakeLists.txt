# scrcpy-gui build file.
#
# Targets:
#   scrcpy_gui_util, scrcpy_gui_model, scrcpy_gui_sys
#                    static libraries for src/util, src/model, src/sys (no raylib)
#   raygui_impl      raygui's implementation (third-party, relaxed warnings)
#   scrcpy-gui       the application (ui/, app.c, main.c) linked with raylib
#   test_*           one test program per file in tests/ (run with ctest)

cmake_minimum_required(VERSION 3.20)
project(scrcpy_gui VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

enable_testing()

# ---------------------------------------------------------------------------
# raylib (vendored in third_party/raylib, version 6.2)
# ---------------------------------------------------------------------------
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/raylib EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Strict warnings for our own code (third-party code is not affected).
# ---------------------------------------------------------------------------
function(scrcpy_gui_strict_warnings target_name)
    if(MSVC)
        # 4996: MSVC calls fopen/getenv "unsafe"; we follow CODING_RULES.md instead.
        # /utf-8: source files are UTF-8 (labels such as "90°"); without it MSVC
        # reads them in the system code page and garbles those characters.
        target_compile_options(${target_name} PRIVATE /W4 /WX /wd4996 /utf-8)
        target_compile_definitions(${target_name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Werror)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Core libraries (must never depend on raylib):
#   scrcpy_gui_util   src/util/   standard C only
#   scrcpy_gui_model  src/model/  uses util
#   scrcpy_gui_sys    src/sys/    uses util
# Keeping them separate lets each part be built and tested on its own.
# ---------------------------------------------------------------------------
file(GLOB UTIL_SOURCES CONFIGURE_DEPENDS src/util/*.c)
add_library(scrcpy_gui_util STATIC ${UTIL_SOURCES})
target_include_directories(scrcpy_gui_util PUBLIC src)
scrcpy_gui_strict_warnings(scrcpy_gui_util)

file(GLOB MODEL_SOURCES CONFIGURE_DEPENDS src/model/*.c)
if(MODEL_SOURCES)
    add_library(scrcpy_gui_model STATIC ${MODEL_SOURCES})
    target_link_libraries(scrcpy_gui_model PUBLIC scrcpy_gui_util)
    scrcpy_gui_strict_warnings(scrcpy_gui_model)
endif()

file(GLOB SYS_SOURCES CONFIGURE_DEPENDS src/sys/*.c)
# Operating-system files: keep only the ones for the platform being built.
if(WIN32)
    list(FILTER SYS_SOURCES EXCLUDE REGEX "_posix\\.c$")
else()
    list(FILTER SYS_SOURCES EXCLUDE REGEX "_win32\\.c$")
endif()
if(SYS_SOURCES)
    add_library(scrcpy_gui_sys STATIC ${SYS_SOURCES})
    target_link_libraries(scrcpy_gui_sys PUBLIC scrcpy_gui_util)
    scrcpy_gui_strict_warnings(scrcpy_gui_sys)
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
file(GLOB APP_SOURCES CONFIGURE_DEPENDS
    src/main.c
    src/app.c
    src/ui/*.c)

# raygui's implementation is third-party code: it gets its own small library,
# built without our strict warning flags.
add_library(raygui_impl STATIC src/third_party_impl/raygui_impl.c)
target_include_directories(raygui_impl PUBLIC third_party/raygui)
target_link_libraries(raygui_impl PUBLIC raylib)

add_executable(scrcpy-gui ${APP_SOURCES})
target_include_directories(scrcpy-gui PRIVATE src)
target_link_libraries(scrcpy-gui PRIVATE
    scrcpy_gui_model scrcpy_gui_sys scrcpy_gui_util raygui_impl raylib)
scrcpy_gui_strict_warnings(scrcpy-gui)

# The fonts are loaded at run time from an "assets" folder next to the program.
add_custom_command(TARGET scrcpy-gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:scrcpy-gui>/assets)

# ---------------------------------------------------------------------------
# Tests: every tests/test_*.c file becomes its own small program.
# The start of the file name says which library it tests:
#   test_util*.c -> scrcpy_gui_util, test_model*.c -> scrcpy_gui_model,
#   test_sys*.c  -> scrcpy_gui_sys,  test_app*.c   -> src/app.c + model + sys
# ---------------------------------------------------------------------------
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/test_*.c)
foreach(test_source ${TEST_SOURCES})
    get_filename_component(test_name ${test_source} NAME_WE)
    set(extra_sources "")
    if(test_name MATCHES "^test_app")
        # app.c is part of the program, not a library: compile it into the test.
        set(tested_library scrcpy_gui_sys)
        set(extra_sources src/app.c)
    elseif(test_name MATCHES "^test_model")
        set(tested_library scrcpy_gui_model)
    elseif(test_name MATCHES "^test_sys")
        set(tested_library scrcpy_gui_sys)
    else()
        set(tested_library scrcpy_gui_util)
    endif()
    if(TARGET ${tested_library})
        add_executable(${test_name} ${test_source} ${extra_sources})
        target_include_directories(${test_name} PRIVATE tests)
        target_link_libraries(${test_name} PRIVATE ${tested_library})
        if(test_name MATCHES "^test_app")
            target_link_libraries(${test_name} PRIVATE scrcpy_gui_model)
        endif()
        scrcpy_gui_strict_warnings(${test_name})
        add_test(NAME ${test_name} COMMAND ${test_name})
    endif()
endforeach()

# Helper program for test_sys_process: prints its arguments, one per line,
# so the test can check that arguments with spaces and quotes arrive intact.
if(EXISTS ${CMAKE_SOURCE_DIR}/tests/helpers/echo_args.c AND TARGET test_sys_process)
    add_executable(helper_echo_args tests/helpers/echo_args.c)
    scrcpy_gui_strict_warnings(helper_echo_args)
    add_dependencies(test_sys_process helper_echo_args)
    target_compile_definitions(test_sys_process PRIVATE
        ECHO_ARGS_PROGRAM="$<TARGET_FILE:helper_echo_args>")
endif()
