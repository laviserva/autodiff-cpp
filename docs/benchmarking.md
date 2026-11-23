# Benchmarking — Semana 6

Este documento explica qué mide la suite de benchmarks, cómo se ejecuta y cómo
se interpretan los resultados. La suite usa Google Benchmark y vive en
[`benchmarks/bench_tensor.cpp`](../benchmarks/bench_tensor.cpp).

## 1. Qué mide cada benchmark

| Benchmark | Operación | Qué incluye |
|---|---|---|
| `BM_TensorCreate` | Crear un `Tensor<double>` de 32×64×64 | Asignación de memoria y zero-initialization |
| `BM_TensorCopy` | Copiar un tensor existente | Asignación y copia profunda de los datos |
| `BM_TensorFillSpan` | Escribir 1.0 en todos los elementos | Recorrido secuencial de `std::span<double>` |
| `BM_TensorSumSpan` | Sumar todos los elementos | Lectura secuencial de `std::span<const double>` |
| `BM_TensorSumAt` | Sumar con `at({i, j, k})` | Lectura con comprobación de rangos y cálculo de índices 3D |
| `BM_TensorSumAtUnchecked` | Sumar con `operator()` | El mismo recorrido sin comprobar rangos: techo de cualquier mejora de `at()` |

El tensor tiene 32 × 64 × 64 = 131 072 elementos `double`, es decir, 1 MiB de
datos.

## 2. Predicción registrada antes de la corrida oficial

Antes de la corrida que se versiona, la predicción era:

1. **`BM_TensorSumAt` sería el más lento**, porque cada acceso pasa por
   `check_indices()` y calcula el índice lineal con tres multiplicaciones.
2. **`BM_TensorSumSpan` sería más rápido que `SumAt`**, porque recorre memoria
   contigua sin comprobaciones por elemento.
3. **`BM_TensorCopy` sería más lento que `BM_TensorCreate`**, porque además de
   asignar memoria tiene que copiar 1 MiB.
4. **`BM_TensorFillSpan` estaría cerca de `SumSpan`**, porque ambos recorren
   memoria contigua.
5. **`BM_TensorCreate` sería el más rápido** de los que asignan memoria, porque
   solo hace zero-initialization.

La corrida exploratoria inicial sirvió para comprobar que el arnés funcionaba;
la evidencia que se versiona es la corrida oficial posterior a esta predicción.

## 3. Método

- **Build:** `Release` (`-O3 -DNDEBUG`).
- **Repeticiones:** 5.
- **Tiempo mínimo por benchmark:** `0.2s`.
- **Agregados:** media, mediana, desviación estándar y coeficiente de variación.
- **Fuente de datos:** un tensor estático creado fuera del bucle de medición.
- **Optimización del compilador:** se evita con `benchmark::DoNotOptimize` y
  `benchmark::ClobberMemory`.

Comando:

```bash
cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/wsl-release --target run-benchmarks
```

En Windows (preset `release-windows`): `cmake --build build\win-bench --target run-benchmarks`.
Las comprobaciones rápidas desde PowerShell (medir, contar llamadas en el objeto,
tests) están en la §1.0 de [Perfilado y optimización](profiling-y-optimizacion.md).

El target genera:

```text
build/wsl-release/benchmark_results.json
```

## 4. Resultados de la corrida oficial

Máquina de la medición:

- CPU: AMD Ryzen 9 9950X3D, 16 núcleos / 32 hilos.
- Sistema: Linux 7.2.13.
- Compilador: GCC 16.2.1.
- CMake: 4.3.0.
- Fecha: 2026-11-07.
- Commit base: `9b08d73` (la suite de benchmarks aún estaba sin commitear).

| Benchmark | Media | Mediana | CV |
|---|---:|---:|---:|
| `BM_TensorCreate` | 0.005 ms | 0.005 ms | 2.66 % |
| `BM_TensorCopy` | 0.014 ms | 0.014 ms | 0.12 % |
| `BM_TensorFillSpan` | 0.012 ms | 0.012 ms | 0.85 % |
| `BM_TensorSumSpan` | 0.046 ms | 0.046 ms | 0.08 % |
| `BM_TensorSumAt` | 0.068 ms | 0.068 ms | 0.72 % |

Los valores completos están en
[`benchmarks/results/2026-11-07-linux-gcc16-release.json`](../benchmarks/results/2026-11-07-linux-gcc16-release.json).

## 5. Predicción frente a resultado

La tendencia se cumplió:

```text
SumAt > SumSpan > Copy > FillSpan > Create
```

- `SumAt` fue el más lento, como se esperaba por las comprobaciones y el cálculo
  de índices.
- `SumSpan` fue claramente más rápido que `SumAt`.
- `Copy` fue más lento que `Create`, porque incluye la copia de 1 MiB.
- `FillSpan` quedó ligeramente por debajo de `Copy`.
- `Create` fue el más rápido.

La diferencia entre `SumSpan` y `SumAt` es la primera pista útil para la Semana 7:
antes de optimizar, hay que perfilar y confirmar dónde se va el tiempo.

## 6. Por qué el compilador puede eliminar un benchmark

El compilador puede observar que el resultado de una operación no se usa y
eliminar el cálculo completo. Por ejemplo:

```cpp
double sum = 0.0;
for (double value : values) {
    sum += value;
}
// Si `sum` no se usa, el bucle puede desaparecer.
```

Para evitarlo:

```cpp
benchmark::DoNotOptimize(sum);
```

`DoNotOptimize` impide que el compilador asuma que el valor es irrelevante.
Cuando el benchmark escribe memoria, `benchmark::ClobberMemory()` actúa como
barrera para que el compilador no reordene o elimine las escrituras.

No basta con “hacer un cálculo”: hay que forzar que el resultado tenga un efecto
observable para el compilador.

## 7. Reproducibilidad y límites

- Los resultados son de **esta máquina**. No se comparan con los de otra CPU como
  si fueran equivalentes.
- La carga del sistema afecta la varianza. El campo `cv` ayuda a detectar
  mediciones ruidosas.
- Un benchmark de una sola corrida no demuestra nada. Se usan 5 repeticiones y
  agregados.
- Los benchmarks actuales miden operaciones de `Tensor`, no rendimiento de
  autodiff. El motor de autodiff llegará más adelante.
- `BM_TensorCopy` mide la copia profunda; el compilador no puede eliminar la
  asignación, pero si se cambia el benchmark hay que revisar que el copiado
  siga siendo observable.

## 8. CI

El job `benchmarks` de GitHub Actions:

1. Configura el preset `release` con `AUTODIFF_BUILD_BENCHMARKS=ON`.
2. Compila `autodiff_benchmarks`.
3. Ejecuta `run-benchmarks`.
4. Publica `benchmark_results.json` como artefacto.

El JSON versionado en `benchmarks/results/` es una línea base local; el artefacto
de CI permite comparar ejecuciones futuras sin ensuciar el repositorio con un
JSON por cada push.

## 9. Cómo añadir un benchmark

1. Añade una función `void BM_Algo(benchmark::State& state)`.
2. Prepara los datos fuera del bucle `for (auto _ : state)`.
3. Dentro del bucle, ejecuta solo la operación que quieres medir.
4. Usa `DoNotOptimize` sobre el resultado y `ClobberMemory` si escribes memoria.
5. Regístralo con `BENCHMARK(BM_Algo)->Unit(benchmark::kMillisecond);`.
6. Ejecuta `run-benchmarks` y actualiza la documentación si cambia la tendencia.

## 10. Ver también

- [Perfilado y optimización guiados por datos](profiling-y-optimizacion.md): el
  método completo, con los comandos de Windows y Linux, cómo se lee un flame graph
  o un reporte de Callgrind, cómo se convierte un porcentaje en ciclos por elemento
  y cómo se distingue una mejora real del ruido. El bloque **§1.0** es la
  verificación rápida copiar-y-pegar para Windows (medir, contar llamadas en el
  objeto y tests, sin entorno de MSVC).
- [Resultados de benchmarks](../benchmarks/results/README.md): las líneas base
  versionadas y sus advertencias.
