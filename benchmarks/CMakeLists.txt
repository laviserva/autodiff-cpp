add_executable(autodiff_benchmarks bench_tensor.cpp bench_memory.cpp)
target_link_libraries(autodiff_benchmarks PRIVATE autodiff_core benchmark::benchmark)

if(TARGET benchmark::benchmark)
    get_target_property(AUTODIFF_BENCHMARK_INCLUDE_DIRS benchmark::benchmark INTERFACE_INCLUDE_DIRECTORIES)
    if(AUTODIFF_BENCHMARK_INCLUDE_DIRS)
        target_include_directories(autodiff_benchmarks SYSTEM PRIVATE ${AUTODIFF_BENCHMARK_INCLUDE_DIRS})
    endif()
endif()

autodiff_enable_warnings(autodiff_benchmarks)
autodiff_enable_clang_tidy(autodiff_benchmarks)

set(AUTODIFF_BENCHMARK_RESULTS "${CMAKE_BINARY_DIR}/benchmark_results.json")

add_custom_target(run-benchmarks
    COMMAND $<TARGET_FILE:autodiff_benchmarks>
        --benchmark_out=${AUTODIFF_BENCHMARK_RESULTS}
        --benchmark_out_format=json
        --benchmark_repetitions=5
        --benchmark_report_aggregates_only=true
        --benchmark_min_time=0.2s
    DEPENDS autodiff_benchmarks
    COMMENT "Running the autodiff benchmark suite"
    VERBATIM
)