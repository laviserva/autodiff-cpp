# Checkpoint de la Semana 6 — Metodología de benchmarking

**Nivel exigido:** N3 — Optimizable.
**Artefacto:** cinco benchmarks reproducibles, resultados versionados y job de CI.

## 1. Prueba de código

- [x] Cinco benchmarks con Google Benchmark.
- [x] Build en `Release`.
- [x] `DoNotOptimize` y `ClobberMemory` usados correctamente.
- [x] Cinco repeticiones y agregados.
- [x] Resultados JSON versionados en
      [`benchmarks/results/2026-11-07-linux-gcc16-release.json`](../../benchmarks/results/2026-11-07-linux-gcc16-release.json).
- [x] Job `benchmarks` en `.github/workflows/ci.yml` (pendiente de la próxima
      ejecución de CI).
- [x] `ctest` pasa 14/14.
- [x] `format-check` y `clang-tidy` limpios.

Comandos:

```bash
cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/wsl-release --target run-benchmarks
ctest --test-dir build/wsl-release --output-on-failure
```

Evidencia:

- [`benchmarks/bench_tensor.cpp`](../../benchmarks/bench_tensor.cpp).
- [`benchmarks/results/README.md`](../../benchmarks/results/README.md).
- [`docs/benchmarking.md`](../benchmarking.md).

## 2. Predicción

Antes de la corrida oficial:

> `BM_TensorSumAt` será el más lento porque `at()` comprueba rangos y calcula
> índices 3D. `BM_TensorSumSpan` será más rápido porque recorre memoria
> contigua. `BM_TensorCopy` será más lento que `BM_TensorCreate` porque además
> de asignar memoria copia 1 MiB. `BM_TensorFillSpan` estará cerca de
> `BM_TensorSumSpan`. `BM_TensorCreate` será el más rápido de los que asignan
> memoria.

Resultado: la tendencia se cumplió.

```text
SumAt > SumSpan > Copy > FillSpan > Create
```

## 3. Prueba de boca

Guion de 5 minutos en inglés:

1. **Why the compiler can remove a benchmark.** If the result is never used, the
   optimizer can delete the whole computation.
2. **`DoNotOptimize` and `ClobberMemory`.** How they create observable effects
   and prevent dead-code elimination or reordering.
3. **What each benchmark measures.** Create, copy, fill via span, sum via span,
   and sum with checked 3D access.
4. **Warm-up, repetitions and variance.** Why one run is not evidence and how
   `cv` helps detect noise.
5. **Prediction vs. result.** Which operation was slowest and why the ordering
   makes sense.

Audio: pendiente de grabar y enlazar.

## 4. Preguntas de seguimiento

- Why can `DoNotOptimize` change the generated code?
- What is the difference between an optimization and measurement noise?
- Why is `at()` slower than `span()`?
- Why is `BM_TensorCopy` slower than `BM_TensorCreate`?
- What would you change to measure only the copy and not the allocation?

## 5. Criterio de cierre

La Semana 6 se considera cerrada cuando:

- los cinco benchmarks corren en CI y publican el JSON;
- la predicción está escrita antes de la corrida oficial;
- los resultados están versionados y documentados;
- puedes explicar en inglés, durante 5 minutos, por qué el compilador puede
  eliminar un benchmark y cómo lo evitas;
- el audio está grabado y enlazado aquí.
