cmake_minimum_required(VERSION 3.22)
project(FugueForge VERSION 1.1.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the plugin needs no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(FUGUE_BUILD_PLUGIN "Build the VST3 plugin (needs JUCE)" ON)
option(FUGUE_BUILD_TESTS "Build unit tests (needs Catch2)" ON)
set(FUGUE_JUCE_DIR "" CACHE PATH "Local JUCE 8 checkout; fetched from GitHub when empty")

if(MSVC)
  add_compile_options(/utf-8 /MP)
endif()

include(FetchContent)

add_library(fugue_core STATIC
  core/Json.cpp core/Lang.cpp core/Theory.cpp core/Transform.cpp core/Rules.cpp core/Model.cpp
  core/Midi.cpp core/Solver.cpp core/Generator.cpp core/Crab.cpp core/Demos.cpp core/Melody.cpp)
target_include_directories(fugue_core PUBLIC core)
if(MSVC)
  target_compile_options(fugue_core PRIVATE /W4)
  target_compile_definitions(fugue_core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_executable(fugue_cli cli/main.cpp cli/utf8.manifest)
target_link_libraries(fugue_cli PRIVATE fugue_core)

if(FUGUE_BUILD_TESTS)
  FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.8.1 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${Catch2_SOURCE_DIR}/extras)
  add_executable(fugue_tests tests/test_transform.cpp tests/test_rules.cpp tests/test_io.cpp tests/test_generator.cpp tests/test_lang.cpp)
  target_link_libraries(fugue_tests PRIVATE fugue_core Catch2::Catch2WithMain)
  enable_testing()
  include(Catch)
  catch_discover_tests(fugue_tests)
endif()

if(FUGUE_BUILD_PLUGIN)
  add_subdirectory(plugin)
endif()
