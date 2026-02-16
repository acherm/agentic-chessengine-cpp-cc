cmake_minimum_required(VERSION 3.16)
project(ChessEngine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Common flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_DEBUG "-g -fsanitize=address,undefined")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Main engine
add_executable(engine
    src/main.cpp
    src/bitboard.cpp
    src/position.cpp
    src/movegen.cpp
    src/evaluate.cpp
    src/search.cpp
    src/uci.cpp
    src/timeman.cpp
    src/tt.cpp
    src/movepick.cpp
)
target_include_directories(engine PRIVATE src)

# Perft test
add_executable(perft_test
    tests/perft_test.cpp
    src/bitboard.cpp
    src/position.cpp
    src/movegen.cpp
)
target_include_directories(perft_test PRIVATE src)
