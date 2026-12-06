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
- A Google Benchmark suite for `Tensor` (access, copies and memory locality), with a
  versioned baseline and a CI artifact.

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
docs/        ownership rules, toolchain, profiling guide and checkpoint evidence
benchmarks/  Google Benchmark suite and versioned results
cmake/       CMake helper modules (CompilerWarnings.cmake)
```

See [docs/toolchain.md](docs/toolchain.md) for the toolchain checklist,
[docs/checkpoints/BLOQUE-1.md](docs/checkpoints/BLOQUE-1.md) for the Block 1 evidence,
[docs/templates.md](docs/templates.md) for the Week 5 template notes,
[docs/benchmarking.md](docs/benchmarking.md) for the benchmark methodology,
and [docs/profiling-y-optimizacion.md](docs/profiling-y-optimizacion.md) for the
step-by-step profiling and optimization tutorial (commands for Windows and Linux).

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

## Type constraints (C++20 concepts)

`Tensor<T>` and `dtype_of<T>()` accept exactly three types. That set is defined **once**,
as a concept:

```cpp
template <typename T>
concept Numeric = std::same_as<T, double> || std::same_as<T, float> ||
                  std::same_as<T, std::int32_t>;

template <Numeric T = double>
class Tensor { ... };
```

**Why a concept and not a `static_assert`.** The set of allowed types used to be written
twice — once inside `Tensor` and once inside `dtype_of` — and the two copies could drift
apart. They did: a first attempt at the concept admitted only `double` and `float`, because
it was copied from one of the two lists, while the class also supports `int32_t`. The test
suite caught it. With a single definition that failure mode is gone.

### Error message: before and after

Instantiating `Tensor<std::string>`. Real compiler output from MSVC 19.44 (the messages are
localized; this is the Spanish locale).

**Before — `static_assert` inside the class.** Four lines, and the error is reported inside
the library header:

```text
tensor.hpp(59): error C2338: static_assert failed: 'Tensor<T> only support float, double or int32_t'
tensor.hpp(59): note: el contexto de creación de instancias de la plantilla (el más antiguo primero) es
error_antes.cpp(8): note: Vea la referencia a la creación de una instancia de clase plantilla "Tensor<std::string>" que se está compilando
```

**After — with the `Numeric` concept.** More lines, but the error is reported at the line that
made the mistake, and the compiler derives *why* each alternative failed instead of repeating
a hand-written sentence:

```text
error_despues.cpp(20): error C7602: "Tensor": no se cumplen las restricciones asociadas
error_despues.cpp(12): note: vea la declaración de 'Tensor'
error_despues.cpp(11): note: el concepto 'Numeric<std::string>' se evaluó como falso
error_despues.cpp(8): note: el concepto 'std::same_as<std::string,double>' se evaluó como falso
error_despues.cpp(8): note: 'std::string' y 'double' son tipos diferentes
```

The message is **longer, not shorter**. The gain is not length:

| | `static_assert` | concept |
|---|---|---|
| Error points at the user's line | No — points inside the header | **Yes** |
| Explains why it failed | No — repeats a fixed string | **Yes** — derived from the constraint |
| Constraint visible in the signature | No | **Yes** |
| Lets the compiler pick another overload | **No** — hard error | **Yes** — the template simply does not match |
| Hand-written message to keep in sync | Yes | No |

The last two rows are the ones that cannot be obtained by writing a better message. A
`static_assert` is evaluated *after* instantiation begins, so it can only abort. A concept is
evaluated *before* instantiation, so a failed constraint means "this template does not apply"
and overload resolution can continue.

## Benchmarks

The suite lives in `benchmarks/` and is disabled by default. Build and run it with:

```bash
cmake --preset release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build --preset release --target run-benchmarks
```

This produces `benchmark_results.json` inside the preset's binary directory —
`build/Linux/release/` on Linux, `build/Windows/release/` on Windows — which is also the
path the CI artifact uploads. The versioned baseline is in
[`benchmarks/results/`](benchmarks/results/), and the methodology, prediction and results
are documented in [docs/benchmarking.md](docs/benchmarking.md).

Current benchmarks. Access and copies, in
[`benchmarks/bench_tensor.cpp`](benchmarks/bench_tensor.cpp):

- `BM_TensorCreate`
- `BM_TensorCopy`
- `BM_TensorFillSpan`
- `BM_TensorSumSpan`
- `BM_TensorSumAt`
- `BM_TensorSumAtUnchecked` — the same traversal through `operator()`, used as the
  ceiling of any `at()` optimization

Memory locality and allocation, in
[`benchmarks/bench_memory.cpp`](benchmarks/bench_memory.cpp):

- `BM_TensorSumRows_*` and `BM_TensorSumCols_*` (1, 8 and 128 MiB) — the same tensor and
  the same sum with only the loop order changed: 2.26×, 7.08× and 12.68× slower when the
  traversal jumps. Evidence and limits in [SEMANA-10](docs/checkpoints/SEMANA-10.md).
- `BM_AllocNaive/*` and `BM_AllocPool/*` — reserving each block versus cutting it from a
  pool: 4.54 ns and 28.0 ns per block, against ~0.19 ns per slice.

## Performance history

Public record of measured performance work. Every entry carries a number, the
methodology and — when a change did not land — the reason it was rejected.

| Date | Change | Before | After | Verdict |
|---|---|---:|---:|---|
| 2026-11-07 | MSVC/Windows baseline (`/O2 /Ob2 /DNDEBUG`) | — | `SumAt` 0.186 ms | reference point |
| 2026-11-07 | Add `BM_TensorSumAtUnchecked` (benchmark only) | 0.186 ms | 0.242 ms | **measurement artifact**: the extra call site stopped `flat_index` from being inlined — +30 % with unchanged hot code |
| 2026-11-08 | `AUTODIFF_INLINE` on the index helpers | 0.242 ms | `SumAt` 0.186 ms, `SumAtUnchecked` 0.130 ms | **landed**: 0 `call` sites in the object; control `SumSpan` unchanged at 0.047 ms |
| 2026-11-07 | Fuse bounds check into the index loop | 0.186 ms | 0.219 ms | **no verdict**: the comparison crossed binaries with different inlining |
| 2026-11-22 | Version the "after" baseline (same binary, 4 runs) | — | `SumAt` 0.195 ms, range 0.184–0.197 | **evidence archived**: absolute numbers drift between runs, ratios stay at 4.0 and 1.4 |

What these three experiments established: the cost of the hot loop was decided by an
inliner heuristic, not by the algorithm. Adding one benchmark was enough to make
MSVC emit real `call`s to `flat_index` and lose 30 % of `SumAt` and 50 % of
`BM_TensorSumAtUnchecked`. Forcing the inline in the library removes that
dependency: the compiled object now contains no `call` to the index helpers
(19 → 0), and the fix was measured in the same binary — `SumAt` 0.242 → 0.186 ms
and `SumAtUnchecked` 0.192 → 0.130 ms with the control unchanged. Full analysis in
[docs/checkpoints/SEMANA-8.md](docs/checkpoints/SEMANA-8.md).

Methodology and step-by-step commands:
[docs/profiling-y-optimizacion.md](docs/profiling-y-optimizacion.md) — the
PowerShell copy-paste block for the Windows verification is in §1.0.

Technical write-up in English:
[docs/performance-sumat-inline.md](docs/performance-sumat-inline.md) — the problem,
the hypothesis that failed, the inliner diagnosis, the fix, and the evidence that
the improvement is real rather than noise.

The "after" baseline is versioned at
[`benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json`](benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json)
together with the session's measured noise floor and its caveats. Absolute numbers
move between sessions — `SumAt` ranged 0.184–0.197 ms across four runs of the same
binary — while the ratios stay stable at `SumAt / SumSpan ≈ 4.0` and
`SumAt / SumAtUnchecked ≈ 1.4`.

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

`format-check` compares byte by byte, so the clang-format version is part of the contract.
CI pins it to **23.1.5** (the runner's default, 18, cannot even parse `.clang-format`
because it predates `BreakTemplateDeclarations`). Install the same version locally with
`python3 -m pip install "clang-format==23.1.5"`; see
[docs/toolchain.md](docs/toolchain.md#la-versión-de-clang-format-es-parte-del-contrato).

## CI

The workflow runs:

- Linux GCC in Debug and Release.
- Windows MSVC in Release.
- Linux Clang in Release.
- Linux with AddressSanitizer + UBSan.
- A quality job that installs the pinned `clang-format` and `clang-tidy`, checks formatting
  and builds with `clang-tidy` and `-Werror`.
- A benchmark job that runs the benchmark suite and publishes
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
