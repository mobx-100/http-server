cmake_minimum_required(VERSION 3.16)
project(SimpleHTTPServer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

add_executable(httpserver src/http-server.cpp)
target_include_directories(httpserver PRIVATE include)
target_link_libraries(httpserver PRIVATE Threads::Threads ZLIB::ZLIB)
