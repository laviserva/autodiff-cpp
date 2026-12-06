# Checkpoint de la Semana 10 — Alineación, contigüidad y pool

**Nivel exigido:** N3 — Optimizable.
**Artefacto:** benchmarks de memoria dentro de la suite del CI, los dos sentidos de
"fragmentación" medidos, y una decisión escrita sobre el pool.

## 0. Qué pedía la semana

| Viñeta del plan | Estado |
|---|---|
| `std::allocator`, alineación, `std::aligned_alloc`, `alignas` | ✅ medido (§3); **no** se implementó alocador propio, y se explica por qué (§4 y §7) |
| Por qué la alineación importa para SIMD. Medirlo | ✅ medido (§4) |
| Memoria contigua vs. fragmentada: medir el costo de un tensor no contiguo | ✅ medido (§5) |
| Implementar un pool de memoria simple para el camino caliente | ⚠️ **parcial**: implementado y medido (§6), **no integrado** en el camino caliente, y se explica por qué (§6.4) |

## 1. Entorno y cómo reproducir

Máquina (la que reporta Google Benchmark):

```text
AMD Ryzen 9 9950X3D — 32 hilos, 5547.46 MHz reportados
L1 Data 48 KiB (x16)   L2 1 MiB (x16)   L3 96 MiB (x2)
```

Compilador y flags exactos, tomados de `compile_commands.json`:

```text
g++ (GCC) 16.2.1 20261029
-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -Wshadow
```

Sin `-march=native`. Esto importa y se usa en §4: el binario **no contiene
instrucciones AVX2**, así que la alineación a 32 bytes no puede pagar todavía.

Reproducir:

```bash
cmake --preset release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build --preset release
./build/Linux/release/benchmarks/autodiff_benchmarks \
  --benchmark_filter="BM_(TensorSum|Alloc)" \
  --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```

Código: [`benchmarks/bench_memory.cpp`](../../benchmarks/bench_memory.cpp).

## 2. Predicciones y veredicto

Escritas antes de la corrida oficial.

| Predicción | Resultado | Veredicto |
|---|---|---|
| A 1 MiB el cociente salto/contiguo sería ≈ 1.0, "porque cabe en L2" | **2.26** | ❌ falló: la caché que se llena es la L1 (48 KiB), no la L2 |
| El pool sería 10–30× más rápido que reservar | el cociente no es comparable (§6.3) | ❌ falló la comparación; ✅ se sostiene el costo absoluto por bloque |
| El cociente crecería con el tamaño | 2.26 → 7.08 → 12.68 | ✅ acertó |
| Alinear el inicio del buffer cambiaría el tiempo | 6.1 ms vs 6.1 ms | ✅ acertó (no cambia) |

Las dos predicciones fallidas son parte del resultado: la primera corrige un
modelo de caché equivocado, la segunda corrige una comparación mal planteada.

## 3. Alineación: qué alineación hay hoy

`std::vector<T>` solo garantiza `alignof(T)` (8 bytes para `double`). Lo demás es
casualidad de la implementación. Medido sobre `data().data()`:

| tamaño del vector | `mod 16` | `mod 32` | `mod 64` |
|---|---:|---:|---:|
| 1000 | 0 | **16** | 48 |
| 100 000 | 0 | **16** | 16 |
| 1 000 000 | 0 | **16** | 16 |
| 16 777 216 | 0 | **16** | 16 |

Conclusión: 16 bytes sí, **32 nunca**. Por eso `alignas(32)` en la clase `Tensor`
no arregla nada: `alignas` mueve el objeto, no el buffer que el `vector` reserva
en otra dirección. Para tener 32 bytes haría falta un alocador propio, y eso se
decide con un número en la mano (§4).

## 4. Alineación: ¿da velocidad?

Mismo buffer, mismo bucle, dos desplazamientos del inicio (0 y 8 bytes), 128 MiB,
cinco corridas:

```text
corrida 0: normal 6.4 ms   corrido 6.1 ms
corrida 1: normal 6.3 ms   corrido 6.1 ms
corrida 2: normal 6.1 ms   corrido 6.1 ms
corrida 3: normal 6.1 ms   corrido 6.1 ms
corrida 4: normal 6.1 ms   corrido 6.1 ms
```

**No hay diferencia.** Y era predecible con los flags a la vista: sin
`-march=native` el compilador no emite instrucciones AVX2, así que no hay ninguna
instrucción de 32 bytes que pueda beneficiarse. La alineación paga cuando existe
un kernel vectorizado que la aprovecha; eso llega en las semanas 28–29
(reportes de vectorización y SIMD explícito).

**Decisión:** no se introduce alocador alineado esta semana. Sería un cambio sin
un número que lo justifique, y el proyecto prohíbe ese tipo de cambio.

## 5. Memoria contigua vs. fragmentada: el costo de un tensor no contiguo

### 5.1 Los dos sentidos de "fragmentada"

El plan usa una sola palabra para dos fenómenos distintos. Se midieron los dos:

| Sentido | Qué es | Dónde se mide |
|---|---|---|
| Fragmentación del **acceso** | los datos existen, pero el orden de lectura salta por la memoria | §5.2–§5.6 |
| Fragmentación de las **reservas** | muchos bloques pequeños pedidos por separado, dispersos, con su costo de gestión | §6 |

### 5.2 Qué se midió exactamente

Se mide **el mismo `Tensor<double>`**, con los mismos datos y el mismo resultado
(a la derecha de cada línea, el total sumado es idéntico). Lo único que cambia es
el orden de los dos bucles:

```cpp
// contiguo: la ultima dimension gira mas rapido -> la direccion avanza +1
for (std::size_t i = 0; i < filas; ++i)
    for (std::size_t j = 0; j < columnas; ++j)
        total += datos[i * columnas + j];

// con saltos: se intercambian los bucles -> la direccion avanza +columnas
for (std::size_t j = 0; j < columnas; ++j)
    for (std::size_t i = 0; i < filas; ++i)
        total += datos[i * columnas + j];
```

Se usa `span()` y no `at()` a propósito: aquí se mide memoria, no la aritmética de
índices. El benchmark comprueba antes de medir que el tensor es denso
(`Tensor::is_contiguous()`, añadido esta semana) y falla con
`SkipWithError` si no lo fuera.

**Lo que NO se hizo, y hay que decirlo:** no se construyó un tensor con strides
propios ni una vista. El `Tensor` de esta semana siempre es denso, así que el
"tensor no contiguo" se materializa como **patrón de acceso**, no como objeto con
strides distintos. Es una medición válida porque el hardware solo ve direcciones:
la misma secuencia de direcciones produce el mismo comportamiento de caché. Lo
que no se puede afirmar con esta medición es nada sobre tensores que compartan
memoria (vistas), porque esa funcionalidad aún no existe.

### 5.3 Resultados

Medias de 5 repeticiones, `--benchmark_report_aggregates_only=true`:

| Tamaño | Forma | por filas (+1) | con saltos | cociente | GiB/s (+1) | GiB/s (salto) | `cv` máximo |
|---|---|---:|---:|---:|---:|---:|---:|
| 1 MiB | 1024 × 128 | 0.046 ms | 0.104 ms | **2.26×** | 21.2 | 9.4 | 0.51 % |
| 8 MiB | 1024 × 1024 | 0.370 ms | 2.62 ms | **7.08×** | 21.2 | 3.0 | 1.26 % |
| 128 MiB | 4096 × 4096 | 6.05 ms | 76.7 ms | **12.68×** | 20.7 | 1.64 | 0.18 % |

El tiempo del recorrido contiguo es **plano** (≈21 GiB/s útiles en los tres
tamaños): el prefetch y las líneas de 64 bytes hacen su trabajo. El recorrido con
saltos cae de 9.4 a 1.64 GiB/s: cada acceso usa 1 de los 8 `double` de la línea.

La dispersión es baja (`cv` ≤ 1.26 %), así que la diferencia no es ruido: el
cociente mínimo (2.26) está dos órdenes de magnitud por encima del `cv` de esas
mismas líneas.

### 5.4 Por qué el cociente crece con el tamaño

Porque cambia **qué caché** se llena:

| Tamaño | Cabe en | Qué pasa |
|---|---|---|
| 1 MiB | L2 (1 MiB) y L3, **no** en L1 (48 KiB) | los saltos fallan en L1 y aciertan en L2: 2× |
| 8 MiB | L3 (96 MiB), **no** en L2 | los saltos van a L3: 7× |
| 128 MiB | no cabe en L3 | los saltos van a RAM: 12.7× |

### 5.5 Por qué 1 MiB dio 2.26 y no 1.00

Porque la predicción comparó contra la caché equivocada. "Cabe en L2" no sirve:
un recorrido con saltos de 1 KiB falla en **L1** en cada acceso, y L1 son 48 KiB.
La L2 lo salva de ir a RAM, pero un acierto en L2 cuesta más que uno en L1. De ahí
el 2.26× incluso en el caso "pequeño".

### 5.6 Qué significa para el motor

1. **Un tensor cabe o no cabe, y hay que decirlo de cuál caché.** Los benchmarks
   de la semana 6–8 usan 32×64×64 = 1 MiB, que no cabe en L1: sus números son de
   L2, no de L1.
2. **El orden de los bucles no es cosmético.** En las semanas 19 y 27 (iterador
   con strides, fusión de kernels) la decisión "recorro así o materializo" vale
   entre 2× y 12×.
3. **Un 2× ya es motivo para materializar.** Si una operación va a leer un tensor
   en orden no contiguo más de una vez, conviene copiarlo a un buffer contiguo:
   se paga una copia (banda ancha, ~21 GiB/s) en lugar de 12× en cada acceso.
   Eso es exactamente la pregunta de la semana 19.

### 5.7 Límites de esta medición

- No hay vistas ni strides propios: se midió el patrón de acceso (ver §5.2).
- Un solo hilo; nada de esto dice qué pasa con OpenMP (semana 22).
- Sin `-march=native`, así que la auto-vectorización es de 128 bits como máximo.
- El tensor se reserva una vez, fuera del bucle: no se mide el costo de crear.
- La suma es una operación trivial (sumar `double`s); con más cómputo por
  elemento, el costo de los saltos se diluye.

## 6. Pool: qué está hecho y qué no

### 6.1 Lo implementado

`PoolDeDoubles` en [`benchmarks/bench_memory.cpp`](../../benchmarks/bench_memory.cpp):
un `std::vector<double>` como tablón, un contador de lo repartido, `reserva(n)`
que corta un trozo y `libera_todo()` que reinicia el contador. Veinte líneas, sin
`new`/`delete` a mano y sin alocadores propios.

Es la versión de juguete: sirve para medir el costo de reservar contra el costo de
repartir, y nada más.

### 6.2 Números

1000 bloques por iteración, medias de 5 repeticiones:

| Bloque | Reservando cada uno | Desde el pool | Por bloque (reserva) | Por bloque (pool) |
|---|---:|---:|---:|---:|
| 64 B (8 `double`s) | 4.54 µs | 0.190 µs | **4.54 ns** | 0.19 ns |
| 8 KiB (1024 `double`s) | 28.0 µs | 0.190 µs | **28.0 ns** | 0.19 ns |

Lo que se sostiene de esta tabla: **reservar cuesta y depende del tamaño**
(4.54 ns por bloque pequeño, 28.0 ns por bloque de 8 KiB). Con 100 000 bloques
por iteración, eso es 0.45 ms y 2.8 ms respectivamente, en un motor que aún no
hace nada.

### 6.3 Por qué 0.19 ns no es una promesa

El cuerpo de un bump allocator es sumar un contador. El compilador ve que las
direcciones forman una progresión aritmética y reduce el bucle a aritmética, aun
con `benchmark::DoNotOptimize` dentro. Los 0.19 ns miden **el techo del
bookkeeping**, no una mejora real de 24× en un motor.

Se intentó arreglar dos veces: la primera versión medía trabajo distinto en cada
bucle y la segunda dejaba que el compilador borrara las reservas. La versión final
(`d4c` → `bench_memory.cpp`) hace lo mismo en los dos lados, pero el techo sigue
siendo un techo. **La cifra que hay que usar para decidir es la otra: 4.54 ns.**

### 6.4 Lo que NO está hecho: la integración en el camino caliente

El plan pide "un pool de memoria simple **para el camino caliente**". Hoy:

1. El camino caliente medido (sumar un tensor) **no reserva nada**. No hay nada
   que agrupar.
2. La ruta que sí reserva es la construcción y la copia de tensores, y meter el
   pool ahí exige que `Tensor` sea consciente de alocador
   (`std::vector<T, PoolAllocator<T>>`). Eso cambia el tipo de `data()`, obliga a
   pasar el arena por todos los constructores y hay que verificar el contrato de
   `noexcept` del movimiento. Se comprobó que **es posible** sin romperlo (un
   alocador con `propagate_on_container_move_assignment = true` lo mantiene),
   pero es una decisión de arquitectura, no un cambio de una tarde.
3. El grafo de cómputo —el primer camino caliente que reserva de verdad, una vez
   por nodo y por iteración— **no existe todavía**. Llega en las semanas 11–14.

### 6.5 Decisión

> No se integra el pool en la biblioteca esta semana. Se deja implementado y
> medido en `benchmarks/`, como evidencia.
>
> Motivo: no existe todavía un camino caliente que reserve, y el único candidato
> (`Tensor` con alocador propio) es una decisión de propiedad de memoria que el
> plan coloca en la semana 14 ("¿quién es dueño de qué? `shared_ptr` vs. arena").
>
> Criterio para revisarla: cuando el grafo reserve N bloques por iteración, con N
> medido. Con 4.54 ns por bloque, el pool se justifica a partir de ~10⁵–10⁶
> reservas por iteración; por debajo de eso, no mueve la aguja.

## 7. Cambios de código de la semana

Solo uno en la biblioteca:

```cpp
// include/tensor.hpp
[[nodiscard]] bool is_contiguous() const noexcept;   // 17 lineas
```

Devuelve `true` si el recorrido en orden row-major avanza +1 en memoria, es decir,
si `strides[i]` es el producto de los tamaños a su derecha. Hoy siempre es `true`
(no hay forma de construir otro tensor), así que funciona como **guarda**: el
benchmark lo usa para fallar limpio si alguna vez deja de serlo, y en la semana 19
empezará a devolver `false` de verdad.

- Test: `Tensor.IsContiguous` (`ctest` 16/16).
- `benchmarks/CMakeLists.txt`: `bench_memory.cpp` añadido al ejecutable.
- No se tocaron `storage_`, los constructores ni la API de `data()`.

## 8. Prueba de boca (5 minutos, en inglés)

1. Memory is a row of numbered bytes; a `double` takes eight.
2. The CPU reads 64-byte cache lines, not single bytes.
3. An address is 32-byte aligned when it is a multiple of 32. `alignas` moves the
   object, not the buffer a `std::vector` allocates somewhere else.
4. I measured it: the vector gives 16-byte alignment, never 32.
5. I also measured that aligning the start of a buffer changed nothing: 6.1 ms
   versus 6.1 ms. Alignment is not speed by itself. It pays when there is a
   vectorized kernel, and this build has no AVX2.
6. What did pay: the order of the loops. Same tensor, same sum, 2.26×, 7.08× and
   12.68× slower depending on the size — and the reason is which cache gets
   filled: L1 is 48 KiB, L2 is 1 MiB, L3 is 96 MiB.
7. The limit: none of this says anything about strided views, about threads, or
   about tensors that do not fit in RAM.

Audio: pendiente de grabar y enlazar.

## 9. Preguntas de seguimiento

- ¿Por qué 1 MiB no cabe en L1 y por qué eso hace que el cociente sea 2.26?
- El recorrido con saltos suma lo mismo que el contiguo, pero mueve muchos más
  bytes desde la RAM. ¿Por qué el `GB/s` útil baja y no sube el total?
- Si vas a leer un tensor no contiguo tres veces, ¿qué conviene: leerlo así o
  copiarlo antes? ¿Cómo lo decides sin medir?
- ¿Por qué el pool mide 0.19 ns por trozo y por qué eso no es una mejora de 24×?
- ¿Qué habría que cambiar en `Tensor` para que su almacenamiento saliera de un
  pool, y qué se rompe si el alocador tiene estado?

## 10. Criterio de cierre

- [x] benchmark de contigüidad en la suite, con tres tamaños y cinco repeticiones;
- [x] el mismo benchmark corre en CI (job `benchmarks`);
- [x] los dos sentidos de "fragmentación" medidos, con `cv` reportado;
- [x] pool implementado y medido, con el techo declarado;
- [x] decisión sobre el pool escrita, con criterio para revisarla (§6.5);
- [x] predicciones escritas antes de la corrida, incluidas las dos que fallaron;
- [x] `ctest` 16/16 y `format-check` limpio;
- [ ] el guion de §8 dicho en voz alta, cronometrado y grabado;
- [ ] la decisión de §6.5 revisada en la semana 14, con el número de reservas por
      iteración del grafo.
