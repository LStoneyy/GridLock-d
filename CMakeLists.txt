cmake_minimum_required(VERSION 3.28)
project(gridlockd VERSION 0.1.0 DESCRIPTION "Top-down pixel-art unparking game" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

option(GRIDLOCK_SANITIZE "Build gridlock's own targets with ASan+UBSan" OFF)

# Defines BUILD_TESTING (default ON) and calls enable_testing() when it is set.
include(CTest)

include(${CMAKE_SOURCE_DIR}/cmake/Dependencies.cmake)

# Applies the project's own compiler warnings (and, on the debug preset, sanitizers) to one
# of our own targets. Third-party targets fetched in Dependencies.cmake are exempt: their
# include dirs are marked SYSTEM there, and these options are never applied to them.
function(gridlock_apply_target_options target)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(GRIDLOCK_SANITIZE)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

# gridlock_core: the simulation, deliberately without any raylib dependency so it stays
# testable headlessly and reusable by the (later) level checker tool.
add_library(gridlock_core STATIC
    src/core/math.hpp
    src/core/viewport.hpp
    src/core/viewport.cpp
    src/core/vehicle.hpp
    src/core/vehicle.cpp
    src/core/collision.hpp
    src/core/collision.cpp
    src/core/simulation.hpp
    src/core/simulation.cpp
    src/core/scoring.hpp
    src/core/scoring.cpp
    src/core/session.hpp
    src/core/session.cpp
    src/core/level.hpp
    src/core/level.cpp
    src/core/level_repo.hpp
    src/core/level_repo.cpp
    src/core/solver.hpp
    src/core/solver.cpp
    src/core/bot.hpp
    src/core/bot.cpp
    src/core/progress.hpp
    src/core/progress.cpp
    src/core/atomic_file.hpp
    src/core/atomic_file.cpp
    src/core/settings.hpp
    src/core/settings.cpp
    src/core/display_options.hpp
    src/core/display_options.cpp
    src/core/level_grid.hpp
    src/core/level_grid.cpp
)
target_include_directories(gridlock_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gridlock_core PRIVATE nlohmann_json::nlohmann_json)
gridlock_apply_target_options(gridlock_core)

# The solver/bot are O(expanded nodes); under the debug preset's sanitizers that is slow
# enough to risk the level_check CTest's timeout, so they always get -O2 there regardless of
# CMAKE_BUILD_TYPE (the rest of gridlock_core keeps full sanitizer-friendly -O0/-Og).
if(GRIDLOCK_SANITIZE)
    set_source_files_properties(src/core/solver.cpp src/core/bot.cpp PROPERTIES COMPILE_OPTIONS "-O2")
endif()

# gridlockd: the game itself, with raylib for window/input/rendering.
add_executable(gridlockd
    src/game/main.cpp
    src/game/app.hpp
    src/game/app.cpp
    src/game/canvas.hpp
    src/game/canvas.cpp
    src/game/input.hpp
    src/game/input.cpp
    src/game/paths.hpp
    src/game/paths.cpp
    src/game/display.hpp
    src/game/display.cpp
    src/game/screens/screen.hpp
    src/game/screens/menu.hpp
    src/game/screens/menu.cpp
    src/game/screens/play.hpp
    src/game/screens/play.cpp
    src/game/screens/result.hpp
    src/game/screens/result.cpp
    src/game/screens/settings_screen.hpp
    src/game/screens/settings_screen.cpp
    src/game/render/palette.hpp
    src/game/render/palette_raylib.hpp
    src/game/render/raster.hpp
    src/game/render/raster.cpp
    src/game/render/sprites.hpp
    src/game/render/sprites.cpp
    src/game/render/effects.hpp
    src/game/render/effects.cpp
    src/game/render/world_raster.hpp
    src/game/render/world_raster.cpp
    src/game/render/world.hpp
    src/game/render/world.cpp
    src/game/render/hud.hpp
    src/game/render/hud.cpp
    src/game/render/star.hpp
    src/game/render/star.cpp
)
target_include_directories(gridlockd PRIVATE ${CMAKE_SOURCE_DIR}/src ${raylib_SOURCE_DIR}/src/external/glfw/include)
target_link_libraries(gridlockd PRIVATE gridlock_core raylib)
gridlock_apply_target_options(gridlockd)

# The data directory is looked up relative to the executable at runtime (see src/game/paths.*).
# For a dev build, a symlink next to the binary lets it find the source tree's data/ directly.
add_custom_command(TARGET gridlockd POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E create_symlink
            ${CMAKE_SOURCE_DIR}/data
            $<TARGET_FILE_DIR:gridlockd>/data
    COMMENT "Linking data/ next to gridlockd"
)

# gridlock-check: the level checker CLI (phase 5), deliberately without raylib. nlohmann/json
# is only needed for its own --json output, so it is linked here, not into gridlock_core.
add_executable(gridlock-check
    src/tools/level_check.cpp
)
target_include_directories(gridlock-check PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gridlock-check PRIVATE gridlock_core nlohmann_json::nlohmann_json)
gridlock_apply_target_options(gridlock-check)

if(BUILD_TESTING)
    add_executable(gridlock_tests
        tests/test_main.cpp
        tests/test_math.cpp
        tests/test_viewport.cpp
        tests/test_vehicle.cpp
        tests/test_collision.cpp
        tests/test_simulation.cpp
        tests/test_level.cpp
        tests/test_level_repo.cpp
        tests/test_session.cpp
        tests/test_scoring.cpp
        tests/test_solver.cpp
        tests/test_bot.cpp
        tests/test_sprites.cpp
        tests/test_progress.cpp
        tests/test_settings.cpp
        tests/test_display_options.cpp
        tests/test_level_grid.cpp
        src/game/render/palette.hpp
        src/game/render/raster.hpp
        src/game/render/raster.cpp
        src/game/render/sprites.hpp
        src/game/render/sprites.cpp
        src/game/render/effects.hpp
        src/game/render/effects.cpp
        src/game/render/world_raster.hpp
        src/game/render/world_raster.cpp
    )
    target_include_directories(gridlock_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(gridlock_tests PRIVATE gridlock_core doctest::doctest)
    gridlock_apply_target_options(gridlock_tests)

    add_test(NAME gridlock_tests COMMAND gridlock_tests)

    # Runs the checker on every shipped level; generous timeout since the debug preset's
    # sanitizers (solver.cpp/bot.cpp are exempted above, but obstacle/collision code is not)
    # can still be considerably slower than release.
    add_test(NAME level_check COMMAND $<TARGET_FILE:gridlock-check> ${CMAKE_SOURCE_DIR}/data/levels)
    set_tests_properties(level_check PROPERTIES TIMEOUT 600)

    # Exit codes of the CLI: 2 for wrong usage, 1 for a bad level, also with --json and a file
    # name that is not valid UTF-8 (\\377 is an octal escape for printf).
    add_test(NAME level_check_usage COMMAND sh -c
        "\"$1\"; test $? -eq 2 && { \"$1\" --bogus x; test $? -eq 2; }" sh $<TARGET_FILE:gridlock-check>)
    add_test(NAME level_check_bad_name COMMAND sh -c
        "\"$1\" --json \"$(printf 'missing-\\377.json')\"; test $? -eq 1" sh $<TARGET_FILE:gridlock-check>)
endif()

# --- install and package -------------------------------------------------------------------
# Relocatable: gridlockd finds its levels at ../share/gridlockd relative to itself (see
# src/game/paths.cpp).
include(GNUInstallDirs)
set(_licenses ${CMAKE_INSTALL_DATADIR}/licenses/gridlockd)
install(TARGETS gridlockd gridlock-check RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY data/levels DESTINATION ${CMAKE_INSTALL_DATADIR}/gridlockd FILES_MATCHING PATTERN "*.json")
install(FILES packaging/gridlockd.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/gridlockd.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES packaging/THIRD_PARTY.md DESTINATION ${_licenses})
install(FILES ${raylib_SOURCE_DIR}/LICENSE DESTINATION ${_licenses} RENAME raylib.txt)
install(FILES ${raylib_SOURCE_DIR}/src/external/glfw/LICENSE.md DESTINATION ${_licenses} RENAME glfw.txt)
install(FILES ${nlohmann_json_SOURCE_DIR}/LICENSE.MIT DESTINATION ${_licenses} RENAME nlohmann-json.txt)

set(CPACK_GENERATOR TGZ)
set(CPACK_PACKAGE_FILE_NAME gridlockd-${PROJECT_VERSION}-linux-${CMAKE_SYSTEM_PROCESSOR})
set(CPACK_STRIP_FILES ON)
include(CPack)
