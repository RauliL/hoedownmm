cmake_minimum_required(VERSION 3.16)
project(
  hoedownmm
  VERSION
    3.0.7
  DESCRIPTION
    "Standards compliant, fast, secure markdown processing library in C++"
  HOMEPAGE_URL
    "https://github.com/RauliL/hoedownmm"
  LANGUAGES
    CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
SET(CMAKE_EXPORT_COMPILE_COMMANDS ON)

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/include/hoedownmm/version.hpp.in
  ${CMAKE_CURRENT_SOURCE_DIR}/include/hoedownmm/version.hpp
)

add_compile_options(
  "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic;-Werror>"
  "$<$<CXX_COMPILER_ID:MSVC>:/W4;/WX>"
)

add_library(
  hoedownmm
  ./src/autolink.cpp
  ./src/buffer.cpp
  ./src/document.cpp
  ./src/escape.cpp
  ./src/html.cpp
  ./src/html_blocks.cpp
  ./src/html_smartypants.cpp
)
target_include_directories(
  hoedownmm
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

add_executable(
  hoedown
  ./bin/hoedown.cpp
)
target_include_directories(
  hoedown
  PRIVATE
    ./src
)
target_link_libraries(
  hoedown
  PRIVATE
    hoedownmm
)

add_executable(
  smartypants
  ./bin/smartypants.cpp
)
target_include_directories(
  smartypants
  PRIVATE
    ./src
)
target_link_libraries(
  smartypants
  PRIVATE
    hoedownmm
)

if(CMAKE_PROJECT_NAME STREQUAL "hoedownmm")
  install(
    TARGETS
      hoedownmm
    RUNTIME DESTINATION
      bin
    LIBRARY DESTINATION
      lib
    ARCHIVE DESTINATION
      lib
  )
  install(
    DIRECTORY
      ./include/hoedownmm
    DESTINATION
      include
    FILES_MATCHING PATTERN
      "*.hpp"
  )
  add_subdirectory(test)
endif()
