cmake_minimum_required(VERSION 3.24)
project(NungEngine VERSION 0.1.0 LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-fno-fast-math -Wall -Wextra)
endif()

# 1. Headless Core & Simulation (zero SDL / RHI dependencies)
find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG        v3.12.0
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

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
    find_package(SDL3 QUIET)
    if(NOT SDL3_FOUND)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
        add_library(SDL3::SDL3 ALIAS PkgConfig::SDL3)
    endif()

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
