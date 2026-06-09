cmake_minimum_required(VERSION 3.16)
project(mini_redis VERSION 1.0.0 LANGUAGES CXX)

# ─── C++17 ────────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ─── Dependencies (fetched at configure time) ─────────────────────────────────
include(FetchContent)

# nlohmann/json — single header, header-only
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# GoogleTest
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
    GIT_SHALLOW    TRUE
)
# Prevent GoogleTest from overriding our compiler/linker settings on Windows.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ─── Library target (shared by executable + tests) ───────────────────────────
add_library(mini_redis_lib STATIC
    src/LRUCache.cpp
    src/TTLManager.cpp
    src/SnapshotManager.cpp
    src/KeyValueStore.cpp
    src/CommandProcessor.cpp
)

target_include_directories(mini_redis_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(mini_redis_lib PUBLIC
    nlohmann_json::nlohmann_json
    Threads::Threads
)

find_package(Threads REQUIRED)
target_link_libraries(mini_redis_lib PUBLIC Threads::Threads)

# ─── Executable ───────────────────────────────────────────────────────────────
add_executable(mini_redis src/main.cpp)
target_link_libraries(mini_redis PRIVATE mini_redis_lib)

# ─── Tests ────────────────────────────────────────────────────────────────────
enable_testing()

add_executable(mini_redis_tests
    tests/kvstore_tests.cpp
    tests/lru_tests.cpp
)

target_link_libraries(mini_redis_tests PRIVATE
    mini_redis_lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(mini_redis_tests)

# ─── Compiler warnings ────────────────────────────────────────────────────────
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(mini_redis_lib PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(mini_redis      PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(mini_redis_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ─── Snapshots directory ──────────────────────────────────────────────────────
# Ensure the snapshots directory exists next to the binary at build time.
add_custom_command(TARGET mini_redis POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:mini_redis>/snapshots
    COMMENT "Creating snapshots directory"
)
