cmake_minimum_required(VERSION 4.1)
project(setsmith VERSION 0.2.0)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif ()

set(CMAKE_CXX_FLAGS_DEBUG "-ggdb3")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# only on request, a release or a distribution build has to run on other CPUs
option(SETSMITH_NATIVE "Tune for the CPU of this machine" OFF)
if (SETSMITH_NATIVE)
    add_compile_options(-march=native -mtune=native)
    add_link_options(-march=native -mtune=native)
endif ()

# a plain variable, so LTO holds even when the cache says OFF, as a Gentoo build sets it
option(SETSMITH_LTO "Link time optimization" ON)
# build types are case insensitive, debug is Debug
string(TOLOWER "${CMAKE_BUILD_TYPE}" build_type)
if (SETSMITH_LTO AND NOT build_type STREQUAL "debug")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT lto_supported OUTPUT lto_output LANGUAGES CXX)
    if (lto_supported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
        # Debug of a generator with several build types
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_DEBUG FALSE)
        message(STATUS "LTO: on")
    else ()
        message(STATUS "LTO: not supported, building without it (${lto_output})")
    endif ()
else ()
    message(STATUS "LTO: off")
endif ()

enable_testing()
# a long test file takes one thread most of a minute with -O3, what it tests keeps the flags of the build
set(TEST_OPTIMIZATION -O0)
# the tests that need the game data get this file, the test game_data builds it from the ISO in SETSMITH_ISO
set(GAME_DATA_FOR_TESTS ${CMAKE_BINARY_DIR}/test-data/game.sqlite3)

# found here, so that every target that includes sqlite3.h can link SQLite itself
find_package(SQLite3 REQUIRED)

# what both programs share, then the searcher that reads the database and the loader that fills it
add_subdirectory(common)
add_subdirectory(set-search)
add_subdirectory(ass-db)
# saved searches and the state of the game data, everything of the window program that needs no Qt
add_subdirectory(app)

# the window program is optional, everything else builds without Qt
find_package(Qt6 COMPONENTS Widgets Concurrent Test QUIET)
set(missing_qt_parts)
foreach (part Widgets Concurrent Test)
    if (NOT Qt6${part}_FOUND)
        list(APPEND missing_qt_parts ${part})
    endif ()
endforeach ()
if (missing_qt_parts)
    list(JOIN missing_qt_parts ", " missing_qt_text)
    message(STATUS "Qt 6 ${missing_qt_text} not found, the window program setsmith is not built")
else ()
    add_subdirectory(gui)
endif ()

# imports the ISO once per ctest run, before every test that needs the game data
add_test(NAME game_data COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:setsmith-import> -DOUT=${GAME_DATA_FOR_TESTS} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/import_game_data.cmake)
set_tests_properties(game_data PROPERTIES FIXTURES_SETUP game_data)

# app/user_data is the lower layer, it includes nothing of app/search_session
add_test(NAME layers_user_data COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/app/user_data -DFORBIDDEN=search_session/ -DROOTS=${CMAKE_CURRENT_SOURCE_DIR}/app
         -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_includes.cmake)
# the window sees only the narrow import header, not the model of the ISO
add_test(NAME layers_window COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/gui "-DFORBIDDEN=import/importer.h;game/;iso/;model/;sql/;util/"
         -DROOTS=${CMAKE_CURRENT_SOURCE_DIR}/ass-db -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_includes.cmake)
# the check also sees an include written relative to its file
add_test(NAME layers_check_relative COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests/relative_include/user_data -DFORBIDDEN=search_session/
         -DROOTS=${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests/relative_include -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_includes.cmake)
set_tests_properties(layers_check_relative PROPERTIES PASS_REGULAR_EXPRESSION "relative\\.h: \\.\\./search_session/session\\.h")
