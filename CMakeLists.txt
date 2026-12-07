cmake_minimum_required(VERSION 3.24)

project(NEXUS
    VERSION 1.0.0
    DESCRIPTION "NEXUS local LLM platform: TUI/CLI + independent Runtime"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NEXUS_BUILD_TESTS "Build NEXUS Runtime unit tests" ON)
option(NEXUS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(NEXUS_BUILD_CLI "Build the nexus command line tool" ON)
option(NEXUS_BUILD_HUB "Build the legacy NEXUS Hub GUI (Windows only; not part of new development)" OFF)
option(NEXUS_BUILD_SERVER "Build the local HTTP API server (Windows only)" ON)
option(NEXUS_ENABLE_VULKAN "Build the Vulkan backend when headers and volk are available" ON)
option(NEXUS_BUILD_FUZZERS "Build Clang/libFuzzer harnesses" OFF)
option(NEXUS_BUILD_CPP_SDK "Build the cross-platform C++ SDK target" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

add_library(nexus_warnings INTERFACE)
if(MSVC)
    target_compile_options(nexus_warnings INTERFACE /W4 /permissive- /utf-8)
    if(NEXUS_WARNINGS_AS_ERRORS)
        target_compile_options(nexus_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(nexus_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor)
    if(NEXUS_WARNINGS_AS_ERRORS)
        target_compile_options(nexus_warnings INTERFACE -Werror)
    endif()
endif()

if(WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

add_subdirectory(engine)
add_subdirectory(shared)

if(NEXUS_BUILD_SERVER AND WIN32)
    add_subdirectory(server)
endif()

if(NEXUS_BUILD_CLI)
    add_subdirectory(cli)
endif()

if(NEXUS_BUILD_TESTS)
    include(CTest)
    enable_testing()
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/googletest/CMakeLists.txt")
        add_subdirectory(third_party/googletest EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.15.2
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(googletest)
    endif()
    add_subdirectory(tests)
endif()

if(NEXUS_BUILD_HUB AND WIN32)
    add_subdirectory(hub)
endif()

if(NEXUS_BUILD_CPP_SDK)
    add_subdirectory(sdk/cpp)
endif()

if(NEXUS_BUILD_FUZZERS)
    add_subdirectory(fuzz)
endif()
