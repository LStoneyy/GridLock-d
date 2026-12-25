cmake_minimum_required(VERSION 3.24)
project(gridlockd LANGUAGES CXX)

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
)
target_include_directories(gridlock_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gridlock_core PRIVATE nlohmann_json::nlohmann_json)
gridlock_apply_target_options(gridlock_core)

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
    src/game/screens/screen.hpp
    src/game/screens/play.hpp
    src/game/screens/play.cpp
    src/game/screens/result.hpp
    src/game/screens/result.cpp
    src/game/render/world.hpp
    src/game/render/world.cpp
    src/game/render/hud.hpp
    src/game/render/hud.cpp
)
target_include_directories(gridlockd PRIVATE ${CMAKE_SOURCE_DIR}/src)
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
    )
    target_include_directories(gridlock_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(gridlock_tests PRIVATE gridlock_core doctest::doctest)
    gridlock_apply_target_options(gridlock_tests)

    add_test(NAME gridlock_tests COMMAND gridlock_tests)
endif()
