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

## `2026-11-07-windows-msvc1944-release.json`

- **Fecha:** 2026-11-07 22:46.
- **Máquina:** AMD Ryzen 9 9950X3D, 32 CPUs a 4292 MHz, L3 de 96 MiB (x2).
- **Sistema:** Windows, MSVC 19.44.35229 (toolset 14.44.35207), CMake 4.4.3, Ninja.
- **Build:** `Release` con `/MD /O2 /Ob2 /DNDEBUG /Zi` y `/DEBUG` en el enlazador,
  para tener símbolos sin cambiar el codegen.
- **Commit base:** `e26e5de` (estado sin optimizar: es el "antes" de la semana 8).
- **Repeticiones:** 5.
- **Tiempo mínimo:** `0.2s`.
- **Comando:**

  ```bat
  cmake --preset release-windows -B build\win-bench ^
    -DAUTODIFF_BUILD_BENCHMARKS=ON ^
    -DBENCHMARK_ENABLE_WERROR=OFF ^
    "-DCMAKE_CXX_FLAGS_RELEASE=/MD /O2 /Ob2 /DNDEBUG /Zi" ^
    "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG /INCREMENTAL:NO"
  cmake --build build\win-bench --target run-benchmarks
  ```

- **Salida:** `build/win-bench/benchmark_results.json`.

### Advertencias de esta línea base

- **Plan de energía sin fijar:** la CPU corrió a 4292 MHz, no en su frecuencia de
  impulso. Los valores absolutos son conservadores; las comparaciones **dentro de**
  esta línea base son válidas y no se deben cruzar con las de Linux.
- **`BM_TensorCreate` y `BM_TensorCopy` miden el asignador, no el tensor:** en
  esta máquina cuestan 25x y 10x más que en Linux porque el heap devuelve las
  páginas al sistema entre iteraciones. Sirven para detectar regresiones, no como
  control fino: entre dos corridas seguidas variaron un 8 %.
- **Controles estables:** `BM_TensorSumSpan` (cv 0.38 %) y `BM_TensorSumAt`
  (cv 0.56 %). Si alguno de esos dos se mueve entre dos corridas, la máquina
  cambió y la comparación no vale.
- **Cuidado con las flags:** en este directorio, `CMAKE_CXX_FLAGS_RELEASE` puede
  quedar vacío en la caché por las comprobaciones de compilador de Google
  Benchmark, y entonces el "Release" se compila sin `/O2` y sin `/DNDEBUG`. Antes
  de medir, comprobar que `ninja -t commands` muestra `/O2 /Ob2 /DNDEBUG`.

## `2026-11-07-windows-msvc1944-release-sumat-fused.json`

**No es una línea base que haya que batir: es el registro de un intento que se
retiró.** Corresponde a un parche de la Semana 8 que fusionaba la validación de
rangos con el cálculo del índice en `at()`. La comparación no vale porque cruza dos
binarios con distinto inlineado: al añadir `BM_TensorSumAtUnchecked`, `flat_index`
dejó de inlinearse (verificado con `/FAs`: 19 `call`s reales), y con él se fue un
30 % de `SumAt` y un 50 % de la ruta sin comprobaciones, que no había cambiado. El
`SumSpan` del control siguió en 0.047 durante todo el episodio, que es lo que
demuestra que la máquina no cambió:

| Benchmark | baseline | intento | Δ |
|---|---:|---:|---:|
| `BM_TensorSumSpan` (control) | 0.047 ms | 0.047 ms | 0 % |
| `BM_TensorSumAt` | 0.186 ms | 0.219 ms | **+17.7 %** |

El cambio se revirtió. Se conserva el JSON y el benchmark
`BM_TensorSumAtUnchecked` porque juntos produjeron el hallazgo que orienta el
siguiente intento: el cálculo de índices cuesta 2.65 ciclos por elemento, más que
la propia comprobación (1.90). El análisis completo está en
[`docs/checkpoints/SEMANA-8.md`](../../docs/checkpoints/SEMANA-8.md).

## Pendiente: línea base del arreglo `AUTODIFF_INLINE` (2026-11-08)

El arreglo de la Semana 8 —forzar el inline de `flat_index` y `check_indices`—
está verificado en esta máquina: `SumAt` 0.242 → **0.186 ms**, `SumAtUnchecked`
0.192 → **0.130 ms**, control `SumSpan` 0.047 sin moverse, y el objeto compilado
ya no tiene ningún `call` a los ayudantes (19 → 0). Falta versionar el JSON de la
corrida oficial:

```bat
cmake --build build\win-bench --target run-benchmarks
```

y copiarlo aquí como `2026-11-08-windows-msvc1944-release-inline.json`. Los
comandos de verificación rápida (copiar y pegar) están en la §1.0 de
[`docs/profiling-y-optimizacion.md`](../../docs/profiling-y-optimizacion.md).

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
