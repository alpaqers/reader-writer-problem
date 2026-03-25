cmake_minimum_required(VERSION 3.16)
project(reader_writer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(reader_writer src/main.cpp)

find_package(Threads REQUIRED)
target_link_libraries(reader_writer PRIVATE Threads::Threads)
