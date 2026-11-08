# Benchmarks

Suite de benchmarks de `Tensor<T>` con Google Benchmark.

## Benchmarks actuales

| Benchmark | Qué mide |
|---|---|
| `BM_TensorCreate` | Creación y zero-initialization de 32×64×64 `double`. |
| `BM_TensorCopy` | Copia profunda de un tensor de 1 MiB. |
| `BM_TensorFillSpan` | Escritura secuencial con `std::span<double>`. |
| `BM_TensorSumSpan` | Suma secuencial con `std::span<const double>`. |
| `BM_TensorSumAt` | Suma con `at()` y cálculo de índices 3D. |

La metodología, la predicción y los resultados están en
[`docs/benchmarking.md`](../docs/benchmarking.md).

## Activar la suite

Los benchmarks están desactivados por defecto para que un build normal no
descargue Google Benchmark:

```bash
cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/wsl-release --target autodiff_benchmarks
```

## Ejecutar

```bash
cmake --build build/wsl-release --target run-benchmarks
```

El target escribe:

```text
build/wsl-release/benchmark_results.json
```

Para ejecutar el binario directamente:

```bash
./build/wsl-release/benchmarks/autodiff_benchmarks \
  --benchmark_repetitions=5 \
  --benchmark_report_aggregates_only=true \
  --benchmark_min_time=0.2s
```

## Resultados versionados

Las líneas base están en [`results/`](results/). No sobrescribas una línea base
antigua: añade una nueva con fecha, máquina y compilador.

## Reglas para añadir benchmarks

- Prepara los datos fuera del bucle `for (auto _ : state)`.
- Mide solo la operación que quieres medir.
- Usa `benchmark::DoNotOptimize` para que el compilador no elimine el resultado.
- Usa `benchmark::ClobberMemory` después de escribir memoria.
- Usa `Release` o `RelWithDebInfo`, nunca `Debug`.
- Ejecuta con repeticiones y reporta agregados, no una sola corrida.
