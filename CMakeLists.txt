cmake_minimum_required(VERSION 3.25)
project(micrograd_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)

option(AUTODIFF_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(AUTODIFF_ENABLE_CLANG_TIDY "Run clang-tidy while compiling" OFF)
option(AUTODIFF_BUILD_BENCHMARKS "Build the Google Benchmark suite" OFF)

if(AUTODIFF_ENABLE_CLANG_TIDY)
    find_program(AUTODIFF_CLANG_TIDY NAMES clang-tidy)
    if(NOT AUTODIFF_CLANG_TIDY)
        message(FATAL_ERROR "AUTODIFF_ENABLE_CLANG_TIDY=ON but clang-tidy was not found")
    endif()
endif()

# Apply tidy per target instead of using CMAKE_CXX_CLANG_TIDY globally: otherwise
# FetchContent dependencies such as GoogleTest would also be analyzed.
function(autodiff_enable_clang_tidy target)
    if(AUTODIFF_ENABLE_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${AUTODIFF_CLANG_TIDY}")
    endif()
endfunction()

# Librería central
add_library(autodiff_core INTERFACE)
target_include_directories(autodiff_core INTERFACE include)

# Ejecutable principal
add_executable(autodiff_main src/main.cpp)
target_link_libraries(autodiff_main PRIVATE autodiff_core)
autodiff_enable_warnings(autodiff_main)
autodiff_enable_clang_tidy(autodiff_main)

target_compile_definitions(autodiff_main PRIVATE
    BUILD_CONFIG="$<CONFIG>"
    CXX_FLAGS_BASE="${CMAKE_CXX_FLAGS}"
    CXX_FLAGS_CONFIG="$<$<CONFIG:Debug>:${CMAKE_CXX_FLAGS_DEBUG}>$<$<CONFIG:Release>:${CMAKE_CXX_FLAGS_RELEASE}>$<$<CONFIG:RelWithDebInfo>:${CMAKE_CXX_FLAGS_RELWITHDEBINFO}>"
)

# Pruebas
if(BUILD_TESTING)
    find_package(GTest QUIET)
    if(NOT TARGET GTest::gtest_main)
        include(FetchContent)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(googletest)
    endif()

    include(GoogleTest)

    # Test de sanidad (Semana 1)
    add_executable(test_sanity tests/test_sanity.cpp)
    target_link_libraries(test_sanity PRIVATE GTest::gtest_main)
    autodiff_enable_warnings(test_sanity)
    autodiff_enable_clang_tidy(test_sanity)
    gtest_discover_tests(test_sanity)

    # Test de semántica de Tensor (Semanas 2 y 4)
    add_executable(test_tensor tests/test_tensor.cpp)
    target_link_libraries(test_tensor PRIVATE autodiff_core GTest::gtest_main)
    autodiff_enable_warnings(test_tensor)
    autodiff_enable_clang_tidy(test_tensor)
    gtest_discover_tests(test_tensor)
endif()

if(AUTODIFF_BUILD_BENCHMARKS)
    find_package(benchmark QUIET)

    if(NOT TARGET benchmark::benchmark)
        include(FetchContent)
        set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
        set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(
            googlebenchmark
            URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(googlebenchmark)
    endif()

    add_subdirectory(benchmarks)
endif()

# Herramientas de estilo: `format` reescribe los fuentes y `format-check`
# falla si alguno no está formateado. CI ejecuta `format-check`.
find_program(AUTODIFF_CLANG_FORMAT NAMES clang-format)
if(AUTODIFF_CLANG_FORMAT)
    file(GLOB_RECURSE AUTODIFF_FORMAT_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/*.cpp"
    )

    add_custom_target(format
        COMMAND "${AUTODIFF_CLANG_FORMAT}" -i ${AUTODIFF_FORMAT_SOURCES}
        COMMENT "Formatting C++ sources with clang-format"
        VERBATIM
    )

    add_custom_target(format-check
        COMMAND "${AUTODIFF_CLANG_FORMAT}" --dry-run --Werror ${AUTODIFF_FORMAT_SOURCES}
        COMMENT "Checking C++ formatting with clang-format"
        VERBATIM
    )
endif()
