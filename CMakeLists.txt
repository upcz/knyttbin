cmake_minimum_required(VERSION 3.18)

set(CMAKE_CXX_STANDARD 20)

project(knyttbin VERSION 1.0.0 LANGUAGES CXX)

add_executable(knyttbin
    src/main.cpp
    src/knyttbin.cpp
)

target_link_options(knyttbin
    PRIVATE -static
    PRIVATE -static-libgcc
    PRIVATE -static-libstdc++
)
