cmake_minimum_required(VERSION 3.25)

project(Tempo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TEMPO_BUILD_TESTS "Build Tempo test targets" ON)

set(TEMPO_WARNING_FLAGS)
if(MSVC)
  list(APPEND TEMPO_WARNING_FLAGS /W4 /permissive-)
else()
  list(APPEND TEMPO_WARNING_FLAGS -Wall -Wextra -Wpedantic)
endif()

add_library(tempo_core STATIC
  src/core/board.cpp
  src/core/move.cpp
  src/core/movegen.cpp
  src/core/notation.cpp
  src/core/variant.cpp
  src/core/zobrist.cpp
)

target_compile_features(tempo_core PUBLIC cxx_std_17)
target_include_directories(tempo_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(tempo_core PRIVATE ${TEMPO_WARNING_FLAGS})

if(TEMPO_BUILD_TESTS)
  find_package(GTest QUIET)
  if(NOT GTest_FOUND)
    include(FetchContent)

    FetchContent_Declare(
      googletest
      GIT_REPOSITORY https://github.com/google/googletest.git
      GIT_TAG v1.14.0
    )

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
  endif()

  enable_testing()

  include(GoogleTest)

  add_executable(tempo_tests
    tests/test_board.cpp
    tests/test_movegen.cpp
    tests/test_notation.cpp
    tests/test_perft.cpp
  )

  target_compile_features(tempo_tests PRIVATE cxx_std_17)
  target_compile_options(tempo_tests PRIVATE ${TEMPO_WARNING_FLAGS})
  target_link_libraries(tempo_tests PRIVATE tempo_core GTest::gtest_main)

  gtest_discover_tests(tempo_tests)
endif()
