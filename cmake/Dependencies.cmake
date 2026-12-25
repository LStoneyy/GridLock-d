# Third-party dependencies, fetched at configure time and pinned to an exact version and
# SHA-256 hash (see specs/01-fundament.md). gridlock_core must never depend on raylib; only
# gridlockd (and, from phase 3 on, gridlock_core) link the other two.
include(FetchContent)

# --- raylib ------------------------------------------------------------------------------

set(BUILD_EXAMPLES OFF CACHE BOOL "Disable raylib's example/game targets" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build raylib as a static library" FORCE)
set(USE_AUDIO OFF CACHE BOOL "No sound/music in this project" FORCE)

FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
    URL_HASH SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/PatchGlfw.cmake
)
FetchContent_MakeAvailable(raylib)

# raylib's own CMakeLists does not mark its include dirs as SYSTEM (CMake only does this
# automatically for FetchContent_Declare(... SYSTEM), which needs CMake 3.25+; this project
# requires only 3.24). Re-register them as SYSTEM so raylib's warnings never count as ours.
if(TARGET raylib)
    get_target_property(_gridlock_raylib_includes raylib INTERFACE_INCLUDE_DIRECTORIES)
    if(_gridlock_raylib_includes)
        set_target_properties(raylib PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "")
        target_include_directories(raylib SYSTEM INTERFACE ${_gridlock_raylib_includes})
    endif()
    unset(_gridlock_raylib_includes)
endif()

# --- nlohmann/json -------------------------------------------------------------------------

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_SystemInclude ON CACHE BOOL "Expose nlohmann/json headers as SYSTEM" FORCE)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
)
FetchContent_MakeAvailable(nlohmann_json)

# --- doctest (tests only) -------------------------------------------------------------------

if(BUILD_TESTING)
    FetchContent_Declare(
        doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
        URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    )
    FetchContent_MakeAvailable(doctest)
endif()
