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
    EXCLUDE_FROM_ALL SYSTEM  # nothing of it gets installed; its warnings are not ours
    URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
    URL_HASH SHA256=df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/PatchGlfw.cmake
)
FetchContent_MakeAvailable(raylib)

# --- nlohmann/json -------------------------------------------------------------------------

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_SystemInclude ON CACHE BOOL "Expose nlohmann/json headers as SYSTEM" FORCE)

FetchContent_Declare(
    nlohmann_json
    EXCLUDE_FROM_ALL SYSTEM
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
)
FetchContent_MakeAvailable(nlohmann_json)

# --- doctest (tests only) -------------------------------------------------------------------

if(BUILD_TESTING)
    FetchContent_Declare(
        doctest
        EXCLUDE_FROM_ALL SYSTEM
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
        URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    )
    FetchContent_MakeAvailable(doctest)
endif()
