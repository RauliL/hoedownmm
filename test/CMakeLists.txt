include(FetchContent)

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
set(JSON_SystemInclude ON CACHE BOOL "" FORCE)

FetchContent_Declare(
  nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json
  GIT_TAG v3.12.0
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

add_executable(
  runner
  ./runner.cpp
)
target_link_libraries(
  runner
  PRIVATE
    hoedownmm
    nlohmann_json::nlohmann_json
)
target_compile_definitions(
  runner
  PRIVATE
    "HOEDOWN_TEST_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\""
)
enable_testing()
add_test(
  NAME
    markdown
  COMMAND
    runner
)
