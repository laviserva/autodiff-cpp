# Forcing inlining of the index helpers: 0.242 → 0.186 ms on `Tensor::at()`

**Summary.** `Tensor::at()` was costing 6.09 cycles per element against 1.54 for a
contiguous scan. The cause was not the bounds check: MSVC had stopped inlining
`flat_index` and `check_indices`, so every element access paid a real function
call. Marking the two helpers `AUTODIFF_INLINE` restored `SumAt` from 0.242 ms to
**0.186 ms** and put `SumAtUnchecked` at **0.130 ms**. The fix was verified in the
linked object — 19 `call` instructions to the helpers became **0** — and in the
same binary, with a control benchmark that did not move.

This document is the public technical record. The full analysis, including the
prediction that failed, is in
[`checkpoints/SEMANA-8.md`](checkpoints/SEMANA-8.md).

---

## 1. The measurement

Windows, MSVC 19.44.35229, `/MD /O2 /Ob2 /DNDEBUG /Zi`, AMD Ryzen 9 9950X3D at
4292 MHz nominal. Tensor of `32 × 64 × 64` = 131 072 `double` = 1 MiB, which fits
in the 1 MiB per-core L2.

| Benchmark | Operation | Baseline | After fix |
|---|---|---:|---:|
| `BM_TensorSumSpan` | contiguous scan, control | 0.047 ms | 0.047 ms |
| `BM_TensorSumAt` | `at({i, j, k})` | 0.242 ms | **0.186 ms** |
| `BM_TensorSumAtUnchecked` | same loop through `operator()` | 0.192 ms | **0.130 ms** |

In cycles per element: `SumSpan` 1.54, `SumAt` 6.09 before, and the ceiling of any
`at()` improvement is `SumAt / SumAtUnchecked ≈ 1.43x`. **Nothing above that
ceiling is credible** without changing the `at()` contract.

---

## 2. The hypothesis that was wrong

`at()` validated the indices in one pass and then walked them again to compute the
flat offset. Fusing those two loops looked obviously right, and it was written down
as a prediction with numbers before measuring:

- fused validation and offset computation: expected 1.35–1.60x;
- falsification criterion: if `SumAt` did not drop below 0.150 ms, the two-pass
  model was false.

Measured: **0.219 ms, 18 % slower.** The prediction was falsified and the change
was reverted.

Worse, the revert did not restore the number either. `BM_TensorSumAtUnchecked` —
the path without any bounds check, whose source code had not been touched at all —
moved from 0.128 to 0.192 ms across three stable runs, while the control stayed at
0.047 ms. Identical hot code, different time. That is only possible if the binary
changed.

## 3. The actual cause

The benchmark object was disassembled and the calls counted:

```text
$ cl /c /FAs ... benchmarks/bench_tensor.cpp
$ grep -c "call .*flat_index" bench.asm
19
```

`flat_index` was not being inlined. Each element access paid a `call`/`ret` pair
and the construction of a `std::span` object in memory: roughly **2 cycles per
element**, or about 56 µs over 131 072 accesses — which is precisely the
0.242 − 0.186 ms gap.

The reason the inliner changed its mind was the benchmark itself. Adding
`BM_TensorSumAtUnchecked` to the same translation unit added call sites to the
helpers, and MSVC's inlining heuristic decided differently. **No library code
changed; the binary did.**

## 4. The fix

```cpp
#if defined(_MSC_VER)
#define AUTODIFF_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define AUTODIFF_INLINE inline __attribute__((always_inline))
#else
#define AUTODIFF_INLINE inline
#endif
```

`flat_index` and `check_indices` are marked `AUTODIFF_INLINE`. No logic changed:
the same loops, the same `throw` statements in the same order (pinned by the
`Tensor.AtValidationOrder` test), the same `assert`s. The compiler is told **how**
to compile two private helpers, not **what** they do.

Verified on the object that the linker actually used:

```text
call to flat_index:     0   (previously 19)
call to check_indices:  0
```

## 5. Why this is evidence and not a lucky number

Three independent things had to agree, and all three did:

1. **A control that must not move.** `BM_TensorSumSpan` did not use the helpers.
   It stayed at 0.047 ms through every run, with a cv of 0.38 %. If it had moved,
   the machine would have changed and the comparison would have been void.
2. **Magnitude against a measured noise floor.** Four consecutive runs of the same
   binary moved `SumAt` between 0.184 and 0.197 ms — a 7 % spread, and one of those
   runs had a cv of 0.09 % while the next still moved 1.6 %. The difference the fix
   produced is well outside that spread, and it is confirmed by the stable ratios:
   `SumAt / SumSpan` = 3.98–4.10 and `SumAt / SumAtUnchecked` = 1.35–1.44.
3. **A causal mechanism present in the binary.** Nineteen calls before, zero after,
   counted in the linked object rather than inferred from timings. **Time is noisy;
   instruction-level structure is not.**

## 6. What this did not fix

The fix recovered what the inliner had taken away; it did not make `at()` cheap.
The remaining gap is `1.43x`, and a Callgrind profile attributes **46.28 % of all
executed instructions** to the two `for` loops that walk the index list:

```text
10,223,616 (23.14%)   for (std::size_t i = 0; i < indices.size(); ++i)   // check_indices
10,223,616 (23.14%)   for (std::size_t i = 0; i < indices.size(); ++i)   // flat_index
```

270 instructions per `at()` call to do the work of 9. The trip count is unknown at
compile time, so the loops cannot be unrolled. The next step is a fixed-extent
overload — `at(const std::array<std::size_t, N>&)` — which is recorded as pending
in the checkpoint. **It has not been implemented, and its effect has not been
measured.**

## 7. Reproducing this

```bat
cmake --preset release-windows -B build\win-bench ^
  -DAUTODIFF_BUILD_BENCHMARKS=ON -DBENCHMARK_ENABLE_WERROR=OFF ^
  "-DCMAKE_CXX_FLAGS_RELEASE=/MD /O2 /Ob2 /DNDEBUG /Zi" ^
  "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG /INCREMENTAL:NO"
cmake --build build\win-bench --target run-benchmarks
ctest --test-dir build\win-bench --output-on-failure
```

Counting the calls in the object, and the rest of the verification commands, are in
§1.0 of [`profiling-y-optimizacion.md`](profiling-y-optimizacion.md).

## 8. References

- Baseline JSON:
  [`../benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json`](../benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json)
- Full analysis: [`checkpoints/SEMANA-8.md`](checkpoints/SEMANA-8.md)
- Method: [`profiling-y-optimizacion.md`](profiling-y-optimizacion.md)
- Benchmark suite: [`benchmarking.md`](benchmarking.md)
