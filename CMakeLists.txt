cmake_minimum_required(VERSION 3.16)
project(
  hoedownmm
  VERSION
    3.0.7
  DESCRIPTION
    "Standards compliant, fast, secure markdown processing library in C"
  HOMEPAGE_URL
    "https://github.com/RauliL/hoedownmm"
  LANGUAGES
    C
)

add_library(
  hoedownmm
  ./src/autolink.c
  ./src/buffer.c
  ./src/document.c
  ./src/escape.c
  ./src/html.c
  ./src/html_blocks.c
  ./src/html_smartypants.c
  ./src/stack.c
  ./src/version.c
)

add_executable(
  hoedown
  ./bin/hoedown.c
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
  ./bin/smartypants.c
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
