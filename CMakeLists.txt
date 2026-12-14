cmake_minimum_required(VERSION 3.20)
project(audio-preview C CXX)

include(FetchContent)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        6.0
)


FetchContent_MakeAvailable(raylib)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_EXPORT_COMPILE_COMMANDS)
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E create_symlink
    "${CMAKE_BINARY_DIR}/compile_commands.json"
    "${CMAKE_SOURCE_DIR}/compile_commands.json"
  )
endif()

set(CMAKE_CXX_STANDARD 20)

add_executable(leader leaderboard_test.c leaderboard.c sha256.c)
target_link_libraries(leader raylib curl)
target_compile_options(leader PUBLIC "-g")

