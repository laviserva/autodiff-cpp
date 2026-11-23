# Checkpoint de la Semana 8 — Optimización guiada por datos

**Nivel exigido:** N3 — Optimizable.
**Artefacto:** mejora medible con número antes/después, metodología explícita y
entrada pública en inglés.
**Estado:** **cerrado** el 2026-11-22, salvo la prueba de boca (sección 6), que
depende de grabarla. La predicción de la sección 3 se escribió el 2026-11-07 a las
22:48 y se falsó; el arreglo que sí funcionó (`AUTODIFF_INLINE` en los ayudantes de
índice) se aplicó el 2026-11-08, se verificó en el objeto enlazado, se versionó
como línea base el 2026-11-22 y se publicó la entrada en inglés
([`docs/performance-sumat-inline.md`](../performance-sumat-inline.md)).

## 1. Línea base — el "antes"

Medición del estado sin optimizar, en **Windows + MSVC**, con `/O2 /Ob2 /DNDEBUG`:

| Benchmark | media (ms) | mediana (ms) | cv |
|---|---:|---:|---:|
| `BM_TensorCreate` | 0.130 | 0.130 | 1.43 % |
| `BM_TensorCopy` | 0.141 | 0.142 | 1.91 % |
| `BM_TensorFillSpan` | 0.005 | 0.004 | 3.96 % |
| `BM_TensorSumSpan` | 0.047 | 0.047 | 0.38 % |
| `BM_TensorSumAt` | 0.186 | 0.186 | 0.56 % |

Evidencia: [`benchmarks/results/2026-11-07-windows-msvc1944-release.json`](../../benchmarks/results/2026-11-07-windows-msvc1944-release.json).

Detalles de la máquina y las flags en
[`benchmarks/results/README.md`](../../benchmarks/results/README.md).

**Suelo de ruido medido, no heredado:** dos corridas consecutivas del mismo
binario dieron `SumAt` 0.186 y 0.187 ms (+0.5 %) y `SumSpan` 0.047 y 0.047 ms
(0 %). `Create` y `Copy` variaron un 8 % entre corridas: miden el asignador, no
el tensor, y no sirven como control fino.

**Controles de la comparación:** `BM_TensorSumSpan` (memoria contigua, misma
carga de datos, sin comprobaciones) y `BM_TensorSumAt` (mismo bucle, mismo
tensor). Si `SumSpan` se mueve más de un 4 % entre el antes y el después, la
máquina cambió y la comparación no vale.

## 2. Modelo de coste — de porcentaje a ciclos por elemento

131 072 elementos (`32 x 64 x 64`), CPU a 4292 MHz:

| | ns/elemento | ciclos/elemento |
|---|---:|---:|
| `SumSpan` (recorrido contiguo) | 0.359 | **1.54** |
| `SumAt` (`at()` comprobado) | 1.419 | **6.09** |
| sobrecoste de la comprobación | 1.060 | **4.55** |

Referencia en Linux + GCC (mismo código, otra máquina y otro compilador): el
sobrecoste era de **0.81 ciclos por elemento**. Es decir, MSVC paga **5.6 veces
más** por la misma comprobación.

Causa que se va a probar: `at()` recorre los índices **dos veces**
(`check_indices` + `flat_index`), cada pasada es un bucle de longitud dinámica
sobre un `std::span` que MSVC no desenrolla, y `shape_`/`strides_` son
`std::vector`, así que cada iteración vuelve a cargar punteros que no puede
probar invariantes.

Techo de la mejora: `0.186 / 0.047 = 3.96x`. Ninguna cifra por encima de eso es
creíble sin cambiar el contrato de `at()`.

## 3. Predicción — escrita antes del cambio

| Cambio | Efecto esperado en `SumAt` | Fundamento |
|---|---|---|
| Fusionar `check_indices` + `flat_index` en una pasada | **1.35–1.60x** (0.116–0.137 ms) | elimina una de las dos pasadas: 4.55 ciclos de sobrecoste → ~2.3–3.0 |
| Añadir overload de rango fijo (`std::array`, N constante) | **1.5–2.0x** acumulado (0.092–0.122 ms) | N=3 permite desenrollar y desaparece la comprobación del tamaño del span |
| `BM_TensorSumAtUnchecked` (nuevo, con `operator()`) | ≈ `SumSpan` (0.045–0.055 ms) | cuantifica el precio real de elegir la ruta comprobada |
| Control: `BM_TensorSumSpan` | 0.047 ± 0.002 ms | si se mueve, la máquina cambió |

**Criterios de falsación, decididos antes de medir:**

- Si tras la fusión `SumAt` no baja de 0.15 ms (< 1.25x), el modelo "dos pasadas"
  es falso y el coste está en el salto por elemento o en el código que MSVC
  genera alrededor del `throw`. Se dirá así y no se maquillará.
- Si `SumAtUnchecked` tampoco baja de 0.10 ms, el cuello no está en la
  comprobación sino en otra parte (construcción del span o indirección del
  vector) y la hipótesis se replantea.
- Si la ganancia es menor que el suelo de ruido (0.5 %), no se cuenta como mejora.

### Resultado: predicción falsada

Medido el 2026-11-07 a las 23:23, misma máquina, con el control como testigo:

| | antes | después | lectura |
|---|---:|---:|---|
| `SumSpan` (control) | 0.047 ms | 0.047 ms | la máquina no cambió |
| `SumAt` | 0.186 ms | **0.219 ms** | **+18 %: más lento** |
| `SumAtUnchecked` | — | 0.128 ms | el techo no era `SumSpan` |

Se cumplieron las dos condiciones de falsación. El cambio se revirtió.

## 4. El arreglo

Se aplica en dos fases, medidas por separado, para poder atribuir la ganancia.

**Fase 1 — fusión en una sola pasada (aplicada y revertida; se conserva aquí como
registro de lo que se probó y por qué no funcionó).**

- `check_indices()` desaparece; en su lugar hay `checked_flat_index()`, que en el
  mismo bucle valida el rango de cada índice y acumula el índice lineal.
- `shape_` y `strides_` se cachean en punteros locales antes del bucle, porque el
  compilador no puede probar que el `std::vector` no cambia entre iteraciones.
- El contrato de errores se conserva y en el mismo orden: primero el número de
  índices (`std::invalid_argument`), después el rango (`std::out_of_range`). El
  test `Tensor.AtValidationOrder` lo fija.
- `operator()` y su `flat_index` con `assert` no se tocan: la ruta sin
  comprobaciones sigue siendo la misma.

**Fase 2 — overload de rango fijo (pendiente).** Un `at(const std::array<size_t, N>&)`
con N constante en tiempo de compilación, para que el bucle de índices se
desenrolle y desaparezca la construcción del `std::span`. Se decide después de ver
el resultado de la fase 1: si la fase 1 ya agota el margen, no se añade.

**Banco nuevo:** `BM_TensorSumAtUnchecked`, mismo recorrido por `operator()`,
medido con `std::span` explícito para que no dependa de la resolución de
sobrecargas entre fases. Es el techo de la mejora.

## 5. Medición del "después"

Corrida oficial, 5 repeticiones, MSVC 19.44, CPU a 4292 MHz, mismas flags
(`/O2 /Ob2 /DNDEBUG`), misma máquina que la línea base:

| Benchmark | antes | después | Δ |
|---|---:|---:|---:|
| `BM_TensorSumSpan` (control) | 0.047 | 0.047 | 0 % |
| `BM_TensorSumAt` | 0.186 | 0.219 | **+17.7 % (peor)** |
| `BM_TensorSumAtUnchecked` | — | 0.128 | nuevo |

Evidencia: [`benchmarks/results/2026-11-07-windows-msvc1944-release-sumat-fused.json`](../../benchmarks/results/2026-11-07-windows-msvc1944-release-sumat-fused.json),
que es el registro del intento fallido y no una línea base que haya que batir.

### Lectura en ciclos por elemento (131 072 elementos, 4292 MHz)

| | ns/elemento | ciclos/elemento |
|---|---:|---:|
| `SumSpan` (contiguo) | 0.359 | 1.54 |
| `operator()` (`SumAtUnchecked`) | 0.979 | 4.19 |
| `at()` original (antes) | 1.419 | 6.09 |
| `at()` fusionado (después) | 1.671 | 7.17 |

Dos hallazgos, en orden de importancia:

1. **El cálculo de índices cuesta más que la comprobación.** Entre recorrer el
   tensor de forma contigua (1.54 ciclos) y recorrerlo con `operator()` (4.19) hay
   **2.65 ciclos por elemento** que no tienen nada que ver con validar rangos: son
   las tres multiplicaciones, las tres sumas y las cargas de `shape_`/`strides_`
   dentro de un bucle de longitud dinámica que MSVC no desenrolla.
2. **Fusionar empeoró la comprobación.** En el código original costaba 1.90
   ciclos/elemento (6.09 − 4.19); fusionada cuesta 2.98 (7.17 − 4.19). Meter el
   `throw` en el mismo bucle que el acumulador impide desenrollar las tres
   iteraciones y obliga a mantener el acumulador vivo a través de una ruta de
   excepción.

### Diagnóstico: no era el cambio, era el inlineo

`SumAtUnchecked` ejecuta `operator()`, código **idéntico** en las dos versiones, y
aun así pasó de 0.128 a 0.192 ms de forma estable en tres corridas, con `SumSpan`
clavado en 0.047. Con el mismo código, eso solo puede venir del binario. La causa
está en el ensamblador del propio objeto:

```text
$ cl /c /FAs ... benchmarks/bench_tensor.cpp
$ grep -c "call .*flat_index" bench.asm
19
```

`flat_index` **no estaba inlineado**: cada acceso pagaba un `call`/`ret` y la
construcción del `std::span` en memoria, unos 2 ciclos por elemento. Y la
heurística del optimizador cambió al añadir el benchmark `BM_TensorSumAtUnchecked`:
más puntos de llamada en la misma unidad de traducción, y MSVC dejó de inlinear.

Reconstrucción de la historia completa:

| Binario | `flat_index` | `SumAt` | `SumAtUnchecked` |
|---|---|---:|---:|
| baseline (5 benchmarks) | inlineado | 0.186 | — |
| fusionado (6 benchmarks) | 2 puntos de llamada, inlineado | 0.219 | 0.128 |
| revertido (6 benchmarks) | 4 puntos, **no inlineado** | 0.242 | 0.192 |

Ninguna de las dos versiones era buena ni mala por sí misma: el número lo decidía
una heurística del compilador. **El signo del −18 % que se documentó antes queda
retirado**, y la fusión sigue sin veredicto hasta tener un A/B en el mismo binario.

### El arreglo: forzar el inline

`flat_index` y `check_indices` pasan a `AUTODIFF_INLINE` (`__forceinline` en MSVC,
`always_inline` en GCC/Clang), con el porqué escrito en el header. Verificado en
local recompilando con `/FAs`: **0 llamadas** a los dos ayudantes.

Predicción escrita antes de medir. El "antes" es el árbol actual, mismo binario y
mismo conjunto de benchmarks; el único cambio son dos palabras clave:

| Benchmark | antes (sin inline) | predicción | fundamento |
|---|---:|---|---|
| `SumAtUnchecked` | 0.192 | 0.125–0.140 | con el código inlineado ya se midió 0.128 |
| `SumAt` | 0.242 | 0.180–0.200 | recupera los ~2 ciclos/elemento del `call` |
| `SumSpan` (control) | 0.047 | 0.047 ± 0.002 | no usa los ayudantes |

**Falsación:** si `SumAtUnchecked` no vuelve a ~0.128 con las llamadas ya
eliminadas, la hipótesis del inlineo es falsa y hay que buscar en otra parte.

### Resultado: verificado (2026-11-08)

Misma máquina, mismo build (`/MD /O2 /Ob2 /DNDEBUG /Zi`), dos corridas + control;
conteo en el objeto enlazado con `dumpbin /disasm`:

| Benchmark | antes (revertido) | después | predicción | veredicto |
|---|---:|---:|---|---|
| `SumAtUnchecked` | 0.192 | **0.130** | 0.125–0.140 | ✅ |
| `SumAt` | 0.242 | **0.186** | 0.180–0.200 | ✅ |
| `SumSpan` (control) | 0.047 | 0.047 | 0.047 ± 0.002 | quieto |

`call` a `flat_index` / `check_indices` en el objeto: **0 / 0** (antes: 19 / 0).
`ctest`: 15/15. Los comandos de esta verificación, copiables, están en
[`docs/profiling-y-optimizacion.md` §1.0](../profiling-y-optimizacion.md).

`include/tensor.hpp` conserva la implementación original en dos pasadas de `at()`;
la fusión queda como experimento pendiente para un A/B dentro del mismo binario.

### Línea base «después» versionada (2026-11-22)

El criterio de cierre que faltaba. Corrida oficial el 2026-11-22 a las 20:59, con
el comando del target `run-benchmarks` y el commit `eede031`:

| Benchmark | Media | Mediana | cv |
|---|---:|---:|---:|
| `BM_TensorCreate` | 0.148 ms | 0.148 ms | 1.41 % |
| `BM_TensorCopy` | 0.137 ms | 0.137 ms | 0.65 % |
| `BM_TensorFillSpan` | 0.005 ms | 0.005 ms | 4.99 % |
| `BM_TensorSumSpan` (control) | 0.048 ms | 0.048 ms | 0.29 % |
| `BM_TensorSumAt` | 0.195 ms | 0.194 ms | 0.89 % |
| `BM_TensorSumAtUnchecked` | 0.137 ms | 0.135 ms | 3.22 % |

Evidencia: [`benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json`](../../benchmarks/results/2026-11-08-windows-msvc1944-release-inline.json).
Verificación en el objeto enlazado: **0** `call` a `flat_index` y **0** a
`check_indices` (antes del arreglo: 19).

**Suelo de ruido de esa sesión**, cuatro corridas del mismo binario: `SumAt` entre
**0.184 y 0.197 ms** (7 % de dispersión) y el control `SumSpan` entre 0.046 y
0.048 ms. La primera corrida del lote fue la más alta (0.197 ms) y se descartó
como contaminada, según la §6.4 de
[`docs/profiling-y-optimizacion.md`](../profiling-y-optimizacion.md). Los
**cocientes** sí son estables: `SumAt / SumSpan` = 3.98–4.10 y
`SumAt / SumAtUnchecked` = 1.35–1.44.

**Consecuencia para la lectura de este documento:** las cifras de la sección 5
(0.186 y 0.130 ms) son un punto de esa distribución, no una constante del código.
Lo que sostiene el veredicto son tres cosas que no dependen del día: el control no
se movió, la ganancia superó el suelo de ruido, y el mecanismo se verificó en el
binario (19 `call` → 0). La tabla de resultados, con su dispersión y sus
advertencias, está en
[`benchmarks/results/README.md`](../../benchmarks/results/README.md).

## 6. Prueba de boca (10 minutos, grabada)

Pendiente. Estructura prevista: introducción (qué mide el proyecto), cuerpo (el
perfil de la semana 7, el modelo de coste, el arreglo) y cierre (qué números
salieron y qué no se hizo).

## 7. Prueba de límite

Candidatos decididos, y uno de ellos ya ejecutado:

- **La optimización que decidí no hacer: fusionar las dos pasadas de `at()`.** La
  implementé, la medí (+18 % más lenta) y la revertí. El límite está claro: con
  esta forma de compilar, meter la validación dentro del bucle de acumulación es
  peor que dejarla en un bucle aparte, porque el `throw` rompe el desenrollado.
- **No** cambiar `BM_TensorSumAt` a `operator()`/`span()`: mediría dos veces lo
  mismo y destruiría el propósito del benchmark.
- **No** tocar SIMD, alineación ni caché: es la semana 10, y ahora sería
  optimizar a ciegas.
- **No** añadir una tercera API `at_fast()`: `operator()` ya es la ruta rápida y
  está documentada.

## 8. Preguntas de seguimiento

- ¿Por qué el sobrecoste por elemento es 5.6x mayor en MSVC que en GCC con el
  mismo código fuente?
- ¿Qué mide realmente `BM_TensorCreate` en Windows?
- ¿Por qué `FillSpan` y `SumSpan` no están ni cerca en Windows, si en la
  predicción de la semana 6 debían estarlo?
- ¿Qué diferencia hay entre "mejora real" y "ruido" cuando el `cv` es 0.56 %?

## 9. Criterio de cierre

La Semana 8 se considera cerrada cuando:

- [x] el arreglo está aplicado, **con tests en verde** (`ctest` 15/15) y la
      verificación de cero `call` en el objeto enlazado;
- [ ] el arreglo está verificado **con sanitizers** — pendiente: el preset `asan`
      es solo Linux y esta máquina es Windows. MSVC soporta ASan
      (`/fsanitize=address`) pero no UBSan; hasta ejecutarlo, este punto queda
      abierto y se dice así;
- [x] existe una línea base «después» versionada, medida en la misma plataforma
      (sección 5, «Línea base "después" versionada»);
- [x] la mejora está documentada con número antes/después, y también el caso de lo
      que **no** se ganó (secciones 3, 5 y 7);
- [x] `README.md` tiene la entrada pública de rendimiento («Performance history»);
- [x] la entrada técnica en inglés está publicada
      ([`docs/performance-sumat-inline.md`](../performance-sumat-inline.md));
- [ ] puedes explicar en inglés, 10 minutos, cómo supiste que la mejora era real y
      no ruido estadístico — el guion está escrito en
      [`docs/curso/LECCION-10-explicacion-en-ingles.md`](../curso/LECCION-10-explicacion-en-ingles.md)
      (Parte 3); falta ensayarlo en voz alta y cronometrado.

**Lo único que queda abierto es lo que depende de ejecutar o de hablar, no de
escribir.**
