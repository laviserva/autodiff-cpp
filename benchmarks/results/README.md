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

## `2026-11-08-windows-msvc1944-release-inline.json`

**Línea base «después» de la Semana 8.** Es el estado con `flat_index` y
`check_indices` marcados con `AUTODIFF_INLINE`, y cierra el criterio de cierre de
la semana.

- **Fecha de la corrida:** 2026-11-22 20:59. El nombre del fichero conserva la
  fecha del arreglo (2026-11-08), no la de la ejecución.
- **Máquina:** AMD Ryzen 9 9950X3D, 32 CPUs a 4292 MHz, L1d 48 KiB, L2 1 MiB por
  núcleo, L3 96 MiB (x2).
- **Sistema:** Windows.
- **Compilador:** MSVC 19.44.35229 (toolset 14.44.35207), CMake 4.4.3, Ninja.
- **Build:** `Release` con `/MD /O2 /Ob2 /DNDEBUG /Zi`, `/DEBUG` en el enlazador.
- **Commit base:** `eede031` (`perf(tensor): force inline on index helpers`).
  Árbol limpio salvo un directorio sin seguimiento ajeno al trabajo.
- **Repeticiones:** 5. **Tiempo mínimo:** `0.2s`. Agregados: media, mediana,
  desviación estándar y `cv`.
- **Comando:** el del target `run-benchmarks`, invocado directamente para elegir
  el fichero de salida:

  ```bat
  build\win-bench\benchmarks\autodiff_benchmarks.exe ^
    --benchmark_out=benchmarks\results\2026-11-08-windows-msvc1944-release-inline.json ^
    --benchmark_out_format=json --benchmark_repetitions=5 ^
    --benchmark_report_aggregates_only=true --benchmark_min_time=0.2s
  ```

### Verificación del arreglo en el objeto enlazado

```text
call a flat_index:      0   (antes del arreglo: 19)
call a check_indices:   0
```

Un conteo de cero `call` es lo que demuestra que el arreglo está presente en el
binario medido, y no solo en el código fuente.

### Resultados

| Benchmark | Media | Mediana | cv |
|---|---:|---:|---:|
| `BM_TensorCreate` | 0.148 ms | 0.148 ms | 1.41 % |
| `BM_TensorCopy` | 0.137 ms | 0.137 ms | 0.65 % |
| `BM_TensorFillSpan` | 0.005 ms | 0.005 ms | 4.99 % |
| `BM_TensorSumSpan` (control) | 0.048 ms | 0.048 ms | 0.29 % |
| `BM_TensorSumAt` | 0.195 ms | 0.194 ms | 0.89 % |
| `BM_TensorSumAtUnchecked` | 0.137 ms | 0.135 ms | 3.22 % |

### Suelo de ruido de esta sesión — medido, no heredado

Cuatro corridas consecutivas **del mismo binario**, sin recompilar, con el mismo
comando:

| Corrida | `SumSpan` (control) | `SumAt` | `SumAtUnchecked` |
|---|---:|---:|---:|
| 1 | 0.048 ms | 0.197 ms | 0.137 ms |
| 2 | 0.046 ms | 0.184 ms | 0.136 ms |
| 3 | 0.047 ms | 0.187 ms | 0.136 ms |
| 4 (versionada) | 0.048 ms | 0.195 ms | 0.137 ms |

**Lectura honesta de esta tabla:**

- Los valores absolutos de `SumAt` se mueven entre **0.184 y 0.197 ms**: un 7 % de
  dispersión en la misma sesión, sin tocar el binario.
- La dispersión **no es aleatoria**: se agrupa en dos estados (0.184–0.187 frente a
  0.195–0.197) y **el control lo detecta**. Cuando `SumSpan` está en 0.046–0.047
  ms, `SumAt` sale bajo; cuando está en 0.048 ms, sale alto. El control cumple su
  función.
- **Los cocientes son estables** aunque los absolutos no:
  `SumAt / SumSpan` = 3.98–4.10 y `SumAt / SumAtUnchecked` = 1.35–1.44 en las
  cuatro corridas. Por eso el análisis de la Semana 8 se apoya en cocientes y no
  en un número suelto.
- La corrida **1 fue la primera del lote** y salió 0.197 ms. Es el caso que
  documenta la §6.4 de [`docs/profiling-y-optimizacion.md`](../../docs/profiling-y-optimizacion.md):
  **la primera ejecución tras enlazar está contaminada** (antivirus, páginas sin
  mapear) y se descarta. La línea base versionada es la corrida 4, no la 1.
- El **techo de mejora** sigue siendo `0.195 / 0.137 = 1.42x`, coherente con el
  1.43x registrado el 2026-11-08 y con el rango de las cuatro corridas.

### Advertencias de esta línea base

- Ningún número absoluto de esta tabla debe compararse con los de las líneas base
  de Linux: distinto compilador, distinto inlineado, distinta política de memoria.
- `BM_TensorCreate` y `BM_TensorCopy` siguen midiendo el asignador del sistema, no
  el tensor. En esta corrida `Create` (0.148) es más lenta que `Copy` (0.137), al
  contrario que en la línea base del 2026-11-07 (`Create` 0.130, `Copy` 0.141).
  **El orden se invierte entre sesiones**: la diferencia (~8 %) es ruido, no una
  propiedad del código.
- Los comandos de verificación rápida, copiables, están en la §1.0 de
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
