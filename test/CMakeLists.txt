# Host tests: compile the real sketch against the simulated hardware in fakes/.
cmake_minimum_required(VERSION 3.16)
project(gardenino_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(GTest CONFIG QUIET)
if(NOT GTest_FOUND)
  include(FetchContent)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)
  FetchContent_MakeAvailable(googletest)
endif()

enable_testing()
include(GoogleTest)

# ctest runs every test in its own process, so each one starts from a freshly "powered" board
foreach(suite test_firmware test_wiring_mode test_reduced_hardware)
  add_executable(${suite} ${suite}.cpp)
  set_property(SOURCE ${suite}.cpp APPEND PROPERTY OBJECT_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/../gardenino/gardenino.ino)
  # the tests expect the default settings: ignore the developer's secrets.h
  target_compile_definitions(${suite} PRIVATE GARDENINO_IGNORE_SECRETS)
  target_include_directories(${suite} PRIVATE fakes)
  target_compile_options(${suite} PRIVATE -Wall -Wextra)
  target_link_libraries(${suite} PRIVATE GTest::gtest_main)
  if(MINGW)
    target_link_options(${suite} PRIVATE -static)
  endif()
  gtest_discover_tests(${suite})
endforeach()
