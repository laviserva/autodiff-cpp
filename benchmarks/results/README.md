# Resultados de benchmarks

Este directorio guarda líneas base de rendimiento. Cada archivo JSON corresponde
a una ejecución reproducible con una máquina, compilador y commit concretos.

## `2026-11-07-linux-gcc16-release.json`

- **Fecha:** 2026-11-07.
- **Máquina:** AMD Ryzen 9 9950X3D, 16 núcleos / 32 hilos.
- **Sistema:** Linux 7.2.13.
- **Compilador:** GCC 16.2.1.
- **CMake:** 4.3.0.
- **Build:** `Release` (`-O3 -DNDEBUG`).
- **Commit base:** `9b08d73`; la suite de benchmarks todavía estaba sin commitear.
- **Repeticiones:** 5.
- **Tiempo mínimo:** `0.2s`.
- **Comando:**

  ```bash
  cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
  cmake --build build/wsl-release --target run-benchmarks
  ```

- **Salida:** `build/wsl-release/benchmark_results.json`.

## Cómo leer estos resultados

- Son una línea base de **esta máquina**, no un ranking universal.
- El campo `cv` es el coeficiente de variación; valores altos indican ruido.
- No compares directamente con resultados de otra CPU o de otro compilador.
- Para comparar dos versiones del código, usa la misma máquina, el mismo preset y
  el mismo comando.
- La predicción y el análisis están en
  [`docs/benchmarking.md`](../../docs/benchmarking.md).

## Cómo añadir una nueva línea base

1. Ejecuta `run-benchmarks` en un build `Release`.
2. Copia `benchmark_results.json` con un nombre que incluya fecha, sistema y
   compilador.
3. Añade aquí la máquina, flags, commit y comando.
4. No sobrescribas una línea base antigua: añade una nueva.
