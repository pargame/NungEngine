cmake_minimum_required(VERSION 3.24)
project(NungEngine VERSION 0.1.0 LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /fp:precise /W4)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-fno-fast-math -ffp-contract=off -Wall -Wextra)
endif()

include(FetchContent)

# 1. Headless Core & Simulation (zero SDL / RHI dependencies)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.12.0
    GIT_SHALLOW    TRUE
    FIND_PACKAGE_ARGS 3.11 CONFIG
)
FetchContent_MakeAvailable(nlohmann_json)

add_library(nung_core INTERFACE)
target_include_directories(nung_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/engine")

add_library(nung_sim STATIC
    engine/sim/SimConfig.cpp
    engine/sim/Sim.cpp
    engine/sim/Locomotion.cpp
    engine/sim/Combat.cpp
    engine/sim/SimSerialize.cpp
)
target_compile_definitions(nung_sim PRIVATE
    NUNG_TUNING_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/tuning"
)
target_link_libraries(nung_sim PUBLIC nung_core PRIVATE nlohmann_json::nlohmann_json)

add_library(nung_bot STATIC
    engine/sim/ScriptedBot.cpp
)
target_link_libraries(nung_bot PUBLIC nung_sim)

# 2. Headless Server & Tests
add_executable(nung_server
    apps/server/main.cpp
)
target_link_libraries(nung_server PRIVATE nung_bot)

enable_testing()
add_executable(nung_tests
    tests/sim_hash_test.cpp
)
target_link_libraries(nung_tests PRIVATE nung_bot)
add_test(NAME sim_combat_and_hash COMMAND nung_tests)

# 3. Client (macOS Metal RHI v1 + SDL3)
if(APPLE)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.4.22
        GIT_SHALLOW    TRUE
        FIND_PACKAGE_ARGS 3.2 CONFIG
    )
    FetchContent_MakeAvailable(SDL3)

    add_library(nung_rhi_metal STATIC
        engine/rhi/metal/MetalRhi.mm
    )
    target_include_directories(nung_rhi_metal PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/rhi/metal"
    )
    target_compile_options(nung_rhi_metal PRIVATE -fobjc-arc)
    target_link_libraries(nung_rhi_metal PUBLIC
        nung_core
        SDL3::SDL3
        "-framework Metal"
        "-framework QuartzCore"
        "-framework Foundation"
        "-framework Cocoa"
    )

    add_executable(nung_client
        apps/client/main.cpp
        apps/client/ArenaRenderer.cpp
    )
    target_link_libraries(nung_client PRIVATE
        nung_sim
        nung_rhi_metal
        SDL3::SDL3
    )
endif()
