cmake_minimum_required(VERSION 3.16)
project(html2exe VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(html2exe src/main.cpp)
target_compile_definitions(html2exe PRIVATE HTML2EXE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_compile_options(html2exe PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
install(TARGETS html2exe RUNTIME DESTINATION bin)
