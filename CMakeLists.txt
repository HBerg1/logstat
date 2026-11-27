cmake_minimum_required(VERSION 3.28)
project(logstat VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Aucun module C++ dans le projet : évite le scan de modules (fichiers .modmap que clang-tidy ne sait pas lire).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Sanitizers : "address,undefined" ou "thread" (un preset les fixe).
set(LOGSTAT_SANITIZE "" CACHE STRING "Sanitizers à activer (address,undefined | thread)")
option(LOGSTAT_WERROR "Traite les avertissements comme des erreurs" ON)

add_library(logstat_options INTERFACE)
target_compile_options(logstat_options INTERFACE
  -Wall -Wextra -Wpedantic -Wconversion -Wshadow
  $<$<BOOL:${LOGSTAT_WERROR}>:-Werror>)
if(LOGSTAT_SANITIZE)
  target_compile_options(logstat_options INTERFACE
    -fsanitize=${LOGSTAT_SANITIZE} -fno-omit-frame-pointer -fno-sanitize-recover=all)
  target_link_options(logstat_options INTERFACE -fsanitize=${LOGSTAT_SANITIZE})
endif()

find_package(Threads REQUIRED)

add_library(logstat_core
  src/version.cpp src/line_parser.cpp src/stats.cpp src/chunker.cpp src/file_source.cpp
  src/thread_pool.cpp src/analyzer.cpp src/report.cpp src/cli.cpp)
target_include_directories(logstat_core PUBLIC src)
target_link_libraries(logstat_core PUBLIC logstat_options Threads::Threads)

add_executable(logstat src/main.cpp)
target_link_libraries(logstat PRIVATE logstat_core)

add_library(loggen_core tools/loggen_lib.cpp)
target_include_directories(loggen_core PUBLIC tools src)
target_link_libraries(loggen_core PUBLIC logstat_options)

add_executable(loggen tools/loggen.cpp)
target_link_libraries(loggen PRIVATE loggen_core)

enable_testing()
add_subdirectory(tests)
