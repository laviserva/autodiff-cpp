# autodiff-cpp

[![CI](https://github.com/laviserva/autodiff-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/laviserva/autodiff-cpp/actions/workflows/ci.yml)

A reverse-mode automatic differentiation engine written from scratch in modern C++ (C++20),
built step by step toward competitive performance.

## Status

Early stage. Currently implemented:

- `Tensor<T>` for `double`, `float` and `std::int32_t`, with dense row-major strides,
  `std::span` views and value semantics (deep copy / move).
- A default-constructed tensor is the rank-0 scalar `0.0`; any zero dimension produces an
  empty tensor with `size() == 0`.
- Dual-path element access: unchecked `operator()` (zero-overhead hot path) and checked
  `at()` (exception-safe).
- GoogleTest suite for construction, strides, copy/move, spans, generic dtypes, empty and
  singleton dimensions, checked access and overflow.
- Reproducible CMake presets, compiler warnings, `clang-format`, `clang-tidy` and CI on
  Linux (GCC + Clang), Windows (MSVC) and Linux with ASan + UBSan.
- A five-benchmark Google Benchmark suite for `Tensor`, with a versioned baseline and a
  CI artifact.

Autodiff itself is not implemented yet — see [Roadmap](#roadmap).

## Build and test

Requirements: a C++20 compiler (GCC, Clang or MSVC), CMake ≥ 3.25 and network access on the
first configure, because GoogleTest and Google Benchmark are fetched with `FetchContent`.

Linux/macOS:

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Windows (MSVC + Ninja, x64):

```bat
cmake --preset release-windows
cmake --build --preset release-windows
ctest --preset release-windows
```

El preset de Windows fija Ninja y espera el entorno de MSVC (`cl.exe` en `PATH`).
Ejecútalo desde una Developer Command Prompt o deja que CI configure MSVC con
`ilammy/msvc-dev-cmd`.

## Presets

| Preset             | Purpose                                                        |
|--------------------|----------------------------------------------------------------|
| `debug`            | No optimization, full debug info, asserts enabled (Linux/macOS). |
| `release`          | Full optimization (`-O3`), asserts disabled (Linux/macOS).     |
| `debug-windows`    | Debug with MSVC + Ninja, x64. **Windows only**.                |
| `release-windows`  | Release with MSVC + Ninja, x64. **Windows only**.              |
| `relwithdebinfo`   | Optimized with debug symbols — used for profiling.             |
| `asan`             | AddressSanitizer + UBSan. **Linux only**: MSVC has no UBSan.   |
| `clang`            | Release build with `clang++`. **Linux only**.                  |
| `ninja`            | Release build with Ninja. **Linux only**.                      |

Useful options:

```bash
# Fail the build on compiler warnings.
cmake --preset release -DAUTODIFF_WARNINGS_AS_ERRORS=ON

# Run clang-tidy while compiling (fails on any warning).
cmake --preset release -DAUTODIFF_ENABLE_CLANG_TIDY=ON -DAUTODIFF_WARNINGS_AS_ERRORS=ON

# Build the benchmark suite (off by default).
cmake --preset release -DAUTODIFF_BUILD_BENCHMARKS=ON
```

## Layout

```
include/     public headers (Tensor<T>)
src/         executable entry point
tests/       GoogleTest suite (discovered by ctest)
docs/        ownership rules, toolchain and checkpoint evidence
benchmarks/  Google Benchmark suite and versioned results
cmake/       CMake helper modules (CompilerWarnings.cmake)
```

See [docs/toolchain.md](docs/toolchain.md) for the toolchain checklist,
[docs/checkpoints/BLOQUE-1.md](docs/checkpoints/BLOQUE-1.md) for the Block 1 evidence,
[docs/templates.md](docs/templates.md) for the Week 5 template notes,
and [docs/benchmarking.md](docs/benchmarking.md) for the benchmark methodology.

## Error Handling Policy

Following the C++ Zero-Overhead Principle and the design of the STL and PyTorch
(`libtorch`), error handling is stratified by error category and performance requirements:

| Error | Where | Result |
|---|---|---|
| Rank mismatch | `at()` with the wrong number of indices | `std::invalid_argument` |
| Index out of range | `at()` with an index `>= shape()` | `std::out_of_range` |
| Element-count overflow | `Tensor` construction | `std::overflow_error` |
| Zero dimension | `Tensor` construction | Empty tensor, `size() == 0`, no overflow error |
| Shape mismatch | Future binary operations | `TensorResult<T>` = `std::expected`/`tl::expected` with `TensorError` |
| Dtype mismatch | Future binary operations | Same `TensorResult<T>` policy |
| Absence of a value | Future queries | `std::optional` |

- **`operator()` (Unchecked / Fast Path):** Designed for inner numerical loops. Performs
  zero runtime branching in `Release` builds. Preconditions (rank and bounds) are guarded
  via `assert()` in `Debug` builds to catch programmer bugs early without penalizing
  production speed. In `Release`, violating the precondition is undefined behavior.
- **`at()` (Checked / Safe Path):** Validates rank and coordinate bounds at runtime.
- **`std::optional` & `std::expected`:** Intentionally omitted from scalar element indexing
  (`operator()` / `at()`) to preserve reference semantics (`T&`) and avoid wrapper
  branching overhead on hot paths. `std::optional` is reserved for queries where absence
  is a normal state. Shape/dtype mismatches in future operations will use
  `std::expected<Tensor<T>, TensorError>`; because the project is C++20, that alias will
  point to `tl::expected` unless the standard is raised to C++23.

## Benchmarks

The suite lives in `benchmarks/` and is disabled by default. Build and run it with:

```bash
cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/wsl-release --target run-benchmarks
```

This produces `build/wsl-release/benchmark_results.json`. The versioned baseline is in
[`benchmarks/results/`](benchmarks/results/), and the methodology, prediction and results
are documented in [docs/benchmarking.md](docs/benchmarking.md).

Current benchmarks:

- `BM_TensorCreate`
- `BM_TensorCopy`
- `BM_TensorFillSpan`
- `BM_TensorSumSpan`
- `BM_TensorSumAt`

## Quality checks

```bash
# Format all sources.
cmake --build --preset release --target format

# Fail if any source is not formatted (this is what CI runs).
cmake --build --preset release --target format-check

# Static analysis: configure, build and let clang-tidy fail on warnings.
cmake --preset release -DAUTODIFF_ENABLE_CLANG_TIDY=ON -DAUTODIFF_WARNINGS_AS_ERRORS=ON
cmake --build --preset release
```

## CI

The workflow runs:

- Linux GCC in Debug and Release.
- Windows MSVC in Release.
- Linux Clang in Release.
- Linux with AddressSanitizer + UBSan.
- A quality job that installs `clang-format`/`clang-tidy`, checks formatting and builds
  with `clang-tidy` and `-Werror`.
- A benchmark job that runs the five benchmarks and publishes
  `benchmark_results.json` as an artifact.

## Testing

The suite uses GoogleTest. Tests are registered with `gtest_discover_tests`, so `ctest`
runs each test case independently. Current coverage:

- Construction, shape, strides and `dtype()`.
- Unchecked and checked multidimensional access.
- Deep copy and move (without asserting unspecified moved-from state).
- Default scalar, empty dimension and singleton dimensions.
- `at()` rank/bounds errors and constructor overflow.
- `std::span` read/write views.
- Generic `Tensor<double>`, `Tensor<float>` and `Tensor<std::int32_t>`.
- Template argument deduction (CTAD) and `decltype` assertions.

## Roadmap

- [x] Toolchain, presets, cross-platform CI
- [x] `Tensor<T>` with strides and value semantics
- [x] `const` correctness, ownership rules, `clang-format`/`clang-tidy` in CI
- [x] Error-handling policy and edge-case test suite
- [x] GoogleTest
- [x] Google Benchmark suite and versioned baseline
- [ ] Computational graph and reverse-mode backpropagation
- [ ] Benchmarks against reference implementations
- [ ] Generic tensor views and broadcasting (beyond Block 1)

## License

TBD.
