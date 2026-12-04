cmake_minimum_required(VERSION 3.16)
project(
  hoedownmm
  VERSION
    1.0.0
  DESCRIPTION
    "Standards compliant, fast, secure markdown processing library in C++"
  HOMEPAGE_URL
    "https://github.com/RauliL/hoedownmm"
  LANGUAGES
    CXX
)

option(
  HOEDOWNMM_ENABLE_CLI
  "Whether the CLI utility should be built or not."
  OFF
)
option(
  HOEDOWNMM_ENABLE_SMARTYPANTS
  "Whether the smartypants utility should be built or not."
  OFF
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
  ./src/document.cpp
  ./src/escape.cpp
  ./src/html.cpp
  ./src/html_blocks.cpp
  ./src/html_smartypants.cpp
  ./src/render.cpp
)
target_include_directories(
  hoedownmm
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(HOEDOWNMM_ENABLE_CLI)
  add_executable(
    hoedownmm-cli
    ./bin/hoedown.cpp
  )
  target_include_directories(
    hoedownmm-cli
    PRIVATE
      ./src
  )
  target_link_libraries(
    hoedownmm-cli
    PRIVATE
      hoedownmm
  )
endif()

if(HOEDOWNMM_ENABLE_SMARTYPANTS)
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
endif()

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

  if(HOEDOWNMM_ENABLE_CLI)
    install(
      TARGETS
        hoedownmm-cli
      RUNTIME DESTINATION
        bin
    )
  endif()

  if(HOEDOWNMM_ENABLE_SMARTYPANTS)
    install(
      TARGETS
        smartypants
      RUNTIME DESTINATION
        bin
    )
  endif()

  add_subdirectory(test)
endif()
