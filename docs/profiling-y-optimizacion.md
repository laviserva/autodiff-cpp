# Perfilado y optimización guiados por datos

Guía práctica para pasar de "esto va lento" a "esta función cuesta 6.09 ciclos por
elemento, la comprobación son 4.55, y la bajé a X con este cambio, medido así".

Está pensada para que la pueda seguir alguien que nunca ha perfilado, y está
anclada en este repositorio: los comandos son los que se usan aquí y los números
de ejemplo son mediciones reales del proyecto (2026-11-07).

---

## TL;DR — el camino corto

1. Compila **con símbolos y con optimización** (no `Debug`, no `-O0`).
2. Aísla **un** benchmark y perfilalo.
3. Traduce el porcentaje a **ciclos por elemento**: es lo que se compara con el
   código.
4. Escribe **antes de tocar nada** cuánto esperas ganar y por qué.
5. Cambia **una** cosa. Mide. Compara con un **control** que no debía moverse.
6. Guarda la línea base versionada y di también lo que **no** ganaste.

---

## 0. Las tres reglas que evitan el 90 % de los errores

**Regla 1 — Una plataforma por comparación.**
Un "antes" medido con GCC/Linux no se compara nunca con un "después" medido con
MSVC/Windows. Distinto compilador, distinto inlineado, distinta vectorización. Si
cambias de plataforma, repites el "antes" en la plataforma nueva.

**Regla 2 — Una variable por cambio.**
Si en el mismo paso cambias el arreglo, el benchmark y los flags, no aprendes
nada: no puedes atribuir la ganancia. Un cambio, un build, una medición.

**Regla 3 — Siempre hay un control.**
En cada medición incluye algo que **no** debía cambiar (aquí: `BM_TensorSumSpan`,
que recorre el mismo tensor). Si el control se mueve, la máquina cambió y la
comparación no vale. Esta regla salva más conclusiones que cualquier estadística.

---

## 1. Chuleta de comandos

### 1.0 Verificación rápida desde PowerShell (copiar y pegar)

La ruta más corta para verificar un cambio de rendimiento en Windows, sin abrir
el entorno de MSVC (en una PowerShell normal, `cl` no está en el `PATH`).

**1) Medir.** Dos corridas idénticas y el control. El filtro `BM_TensorSumAt`
corre las rutas comprobada y sin comprobar en el mismo binario.

```powershell
cd "D:\Projects\AutoGrad C++"
build\win-bench\benchmarks\autodiff_benchmarks.exe --benchmark_filter="BM_TensorSumAt" --benchmark_min_time=1s --benchmark_repetitions=1
build\win-bench\benchmarks\autodiff_benchmarks.exe --benchmark_filter="BM_TensorSumAt" --benchmark_min_time=1s --benchmark_repetitions=1
build\win-bench\benchmarks\autodiff_benchmarks.exe --benchmark_filter="BM_TensorSumSpan" --benchmark_min_time=1s --benchmark_repetitions=1
```

Qué leer: `SumSpan` debe quedarse en ~0.047 ms (control) y la segunda corrida de
`SumAt`/`SumAtUnchecked` debe caer dentro de ±1 % de la primera.

**2) Contar llamadas en el objeto real** (el `.obj` que enlazó ninja; no
requiere vcvars). Con el inline forzado debe dar `0` y `0`.

```powershell
$obj = "D:\Projects\AutoGrad C++\build\win-bench\benchmarks\CMakeFiles\autodiff_benchmarks.dir\bench_tensor.cpp.obj"
$dumpbin = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\dumpbin.exe"
$d = & $dumpbin /nologo /disasm $obj 2>$null
($d | Select-String 'call.*flat_index').Count
($d | Select-String 'call.*check_indices').Count
```

**3) Listado con código fuente (`/FAs`) sin vcvars.** Ruta completa de `cl.exe` y
`$env:INCLUDE` con MSVC + UCRT (ajusta la versión de MSVC cuando cambie). Escribe
`build\bench_tensor.asm`.

```powershell
cd "D:\Projects\AutoGrad C++\build"
$cl  = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\cl.exe"
$env:INCLUDE = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\include;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\ucrt;C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared"
& $cl /nologo /c /FAs /TP /I"..\include" /I"win-bench\_deps\googlebenchmark-src\include" /DBENCHMARK_STATIC_DEFINE /DWIN32 /D_WINDOWS /EHsc /MD /O2 /Ob2 /DNDEBUG /Zi /std:c++20 /permissive- /Fo:bench_after.obj "..\benchmarks\bench_tensor.cpp"
(Select-String -Path bench_tensor.asm -Pattern 'call\s+\S*flat_index').Count
(Select-String -Path bench_tensor.asm -Pattern 'call\s+\S*check_indices').Count
```

**4) Tests.**

```powershell
ctest --test-dir "D:\Projects\AutoGrad C++\build\win-bench" --output-on-failure
```

**Trampas de esta ruta (todas nos costaron una corrida):**

- `vcvars64.bat` no se "abre" con doble clic: se ejecuta con `call` dentro de un
  `cmd` ya abierto. Los bloques de arriba no lo necesitan.
- Un `bench_tensor.asm` de un build anterior sigue mostrando el conteo viejo: si
  el objeto da 0 y el listado da 19, el listado es viejo. El objeto es el
  artefacto que de verdad se enlazó; el listado se regenera aparte.
- Pegar comandos de PowerShell en Git Bash (`sh`) rompe las rutas (la `\` es
  escape) y `Select-String` no existe. Si el prompt no empieza con `PS`, no es
  PowerShell.
- El filtro `BM_TensorSumAt` es una regex: también corre `BM_TensorSumAtUnchecked`.
  Es a propósito: son el par comprobado/sin comprobar medido en el mismo binario.

### 1.1 Windows (Ninja + MSVC)

Abre **"x64 Native Tools Command Prompt for VS 2022"** (o llama a `vcvars64.bat`
antes de nada: sin el entorno de MSVC, Ninja no encuentra cabeceras ni `rc.exe`).
Si no tienes ese acceso directo, la §1.0 hace lo mismo desde PowerShell sin
entorno de MSVC; y recuerda que `vcvars64.bat` se ejecuta con `call` dentro de un
`cmd` ya abierto, no con doble clic.

```bat
:: Entorno (si no usas el acceso directo del menú Inicio)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

cd /d "D:\Projects\AutoGrad C++"

:: 1) Configurar el build de benchmarks: símbolos sí, optimización también
cmake --preset release-windows -B build\win-bench ^
  -DAUTODIFF_BUILD_BENCHMARKS=ON ^
  -DBENCHMARK_ENABLE_WERROR=OFF ^
  "-DCMAKE_CXX_FLAGS_RELEASE=/MD /O2 /Ob2 /DNDEBUG /Zi" ^
  "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG /INCREMENTAL:NO"

:: 2) OBLIGATORIO: comprobar los flags reales antes de medir
ninja -C build\win-bench -t commands | findstr /C:"bench_tensor"

:: 3) Compilar, listar y correr
cmake --build build\win-bench --target autodiff_benchmarks
build\win-bench\benchmarks\autodiff_benchmarks.exe --benchmark_list_tests
build\win-bench\benchmarks\autodiff_benchmarks.exe

:: 4) Corrida oficial: 5 repeticiones + agregados (media, mediana, stddev, cv)
cmake --build build\win-bench --target run-benchmarks
:: y copiar build\win-bench\benchmark_results.json a benchmarks\results\<fecha>-windows-<compilador>-release.json

:: 5) Filtrar un solo benchmark (para perfilar o iterar rápido)
build\win-bench\benchmarks\autodiff_benchmarks.exe ^
  --benchmark_filter=BM_TensorSumAt --benchmark_min_time=2s --benchmark_repetitions=1

:: 6) Tests
cmake --build build\win-bench --target test_tensor
ctest --test-dir build\win-bench --output-on-failure

:: 7) Build de Debug: assert activos y comprobaciones del STL (_ITERATOR_DEBUG_LEVEL)
cmake --preset debug-windows -B build\win-debug
cmake --build build\win-debug
ctest --test-dir build\win-debug --output-on-failure
```

### 1.2 Linux / WSL (GCC o Clang)

```bash
cd "/mnt/<disco>/Projects/AutoGrad C++"    # ajusta la ruta al montaje de tu WSL

# 1) Build de perfilado: símbolos + optimización, asserts fuera
cmake --preset release -B build/profile-wsl \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O2 -g -DNDEBUG -fno-omit-frame-pointer" \
  -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/profile-wsl --target autodiff_benchmarks

# 2) Comprobar que perf puede tomar eventos
perf --version
perf stat -e task-clock -- ./build/profile-wsl/benchmarks/autodiff_benchmarks \
  --benchmark_filter=BM_TensorSumAt --benchmark_min_time=0.01s --benchmark_repetitions=1

# 3) Grabar y leer el perfil con perf
perf record -g --call-graph dwarf -o build/profile-wsl/perf.data -- \
  ./build/profile-wsl/benchmarks/autodiff_benchmarks \
  --benchmark_filter=BM_TensorSumAt --benchmark_min_time=1s --benchmark_repetitions=1
perf report -i build/profile-wsl/perf.data --stdio | head -40

# 4) Flame graph a partir de perf
git clone --depth 1 https://github.com/brendangregg/FlameGraph.git build/tools/FlameGraph
perf script -i build/profile-wsl/perf.data > build/profile-wsl/perf.script
build/tools/FlameGraph/stackcollapse-perf.pl \
  build/profile-wsl/perf.script > build/profile-wsl/perf.folded
build/tools/FlameGraph/flamegraph.pl \
  --title "BM_TensorSumAt" build/profile-wsl/perf.folded \
  > build/profile-wsl/flamegraph.svg

# 5) Ruta alternativa sin permisos de perf: Callgrind (determinista)
valgrind --tool=callgrind --collect-atstart=no \
  --toggle-collect='*BM_TensorSumAt*' \
  --callgrind-out-file=build/profile-wsl/callgrind.out \
  ./build/profile-wsl/benchmarks/autodiff_benchmarks \
  --benchmark_filter=BM_TensorSumAt --benchmark_min_time=0.05s --benchmark_repetitions=1

callgrind_annotate --inclusive=yes --tree=both --threshold=99 \
  build/profile-wsl/callgrind.out > build/profile-wsl/callgrind-annotate.txt

# 6) Línea base, tests y saneamiento
cmake --preset release -B build/wsl-release -DAUTODIFF_BUILD_BENCHMARKS=ON
cmake --build build/wsl-release --target run-benchmarks
ctest --test-dir build/wsl-release --output-on-failure

cmake --preset asan && cmake --build --preset asan && ctest --preset asan
cmake --build --preset release --target format-check
cmake --preset release -DAUTODIFF_ENABLE_CLANG_TIDY=ON -DAUTODIFF_WARNINGS_AS_ERRORS=ON
cmake --build --preset release
```

### 1.3 Qué hace cada herramienta

| Herramienta | Qué te da | Ruido | Permisos |
|---|---|---|---|
| Google Benchmark (`run-benchmarks`) | tiempo por benchmark, 5 repeticiones, `cv` | medio | ninguno |
| `perf record` | tiempo real por función, con pila de llamadas | medio | kernel (`perf_event_paranoid`) |
| FlameGraph | el perfil como imagen: ancho = coste | hereda el de `perf` | ninguno |
| `valgrind --tool=callgrind` | **instrucciones ejecutadas** por función | **cero** (determinista) | ninguno |
| `callgrind_annotate` | texto con propio / hijos / padres | cero | ninguno |
| ASan + UBSan | errores de memoria y comportamiento indefinido | n/a | ninguno |

La combinación que funciona: **Callgrind para demostrar que el trabajo cambió**
(no tiene ruido) y **Google Benchmark para demostrar que el usuario lo nota**
(tiene ruido, se mide con repeticiones y control).

### 1.4 Si estás en Windows y quieres un perfilador

En Windows **no existen** `perf` ni `valgrind` nativos. Opciones, de menos a más
esfuerzo:

- **Very Sleepy** ([github.com/VerySleepy/verysleepy](https://github.com/VerySleepy/verysleepy)):
  gratuito, un ejecutable, perfilador de muestreo. Necesita los `.pdb` al lado del
  `.exe` (por eso `/Zi` + `/DEBUG`). Pasos: `File > Profile`, eliges el `.exe`,
  pegas los argumentos (`--benchmark_filter=BM_TensorSumAt --benchmark_min_time=2s
  --benchmark_repetitions=1`), directorio de trabajo `build\win-bench\benchmarks`, y
  refrescas símbolos si aparecen como desconocidos.
- **AMD uProf** ([amd.com/developer/uprof](https://www.amd.com/en/developer/uprof.html)):
  gratuito, y como mide por **conteo de instrucciones**, es lo más parecido a
  Callgrind en Windows. Buena opción en CPUs AMD Ryzen/EPYC.
- **PerfView** o el Windows Performance Toolkit (viene con el Windows SDK): más
  pesado; solo si necesitas un flame graph nativo de Windows.
- **Visual Studio IDE**: si tienes el IDE (no solo Build Tools), `Debug >
  Performance Profiler > CPU Usage` con "Show inlined functions" activado.
  Ojo: **Visual Studio Build Tools no incluye el profiler**.

Si no quieres instalar nada: se puede cerrar la semana **sin perfilador**, usando
el experimento controlado de la sección 5.3. El perfil dice dónde; el experimento
controlado cuantifica cuánto. Para un arreglo ya identificado, el experimento
controlado es la evidencia más fuerte.

---

## 2. Estación 1 — Perfilar

**Objetivo:** encontrar *una* función tuya que sea el cuello de botella, con
evidencia, no con intuición.
**Duración:** 45–60 minutos.
**Artefacto:** el reporte guardado y una frase de hipótesis.

Pasos:

1. Compila con símbolos **y** optimización (sección 1). Nunca `Debug` ni `-O0`:
   perfilarías código que no existe en producción.
2. Aísla **un** benchmark (`--benchmark_filter`). Si perfilas los cinco, el
   resultado es un promedio de cosas distintas.
3. Profila con `perf` si el kernel lo permite, y con Callgrind si no.
4. Guarda la salida en el repositorio: sin artefacto archivado, no hay evidencia.

**Qué mirar:** la función con más coste **propio**, no la que más "suena" a
culpable. Y desconfía de la primera lectura: si el coste aparece atribuido a un
**fichero de cabecera**, lo más probable es que el compilador haya inlineado
código de ese fichero dentro del bucle del benchmark.

**Resultado real de este proyecto** (Callgrind, `BM_TensorSumAt`):

```text
44,190,050 (100.0%)  *  BM_TensorSumAt
35,450,880 ( 80.22%) *  include/tensor.hpp: BM_TensorSumAt     <- at() inlineado
 7,174,848 ( 16.24%) *  benchmarks/bench_tensor.cpp: BM_TensorSumAt
 1,560,594 (  3.53%) *  stl_vector.h
```

Lectura correcta: "el 80 % del trabajo está en el cuerpo inlineado de `at()`".
Lectura **incorrecta**: "el fichero `tensor.hpp` es lento".

**Checkpoint:** hipótesis escrita, con fecha, con estas tres piezas: qué función,
qué porcentaje, y por qué crees que es lenta.

---

## 3. Estación 2 — Del porcentaje a los ciclos por elemento

Un porcentaje no se puede comparar con el código. Los **ciclos por elemento**, sí.

**Fórmula:**

```text
ns/elemento      = tiempo_medio_ms * 1e6 / numero_de_elementos
ciclos/elemento  = ns/elemento * frecuencia_GHz
```

**Ejemplo medido aquí** (131 072 elementos = 32 x 64 x 64, CPU a 4292 MHz):

| | tiempo | ns/elemento | ciclos/elemento |
|---|---:|---:|---:|
| `SumSpan` (recorrido contiguo) | 0.047 ms | 0.359 | 1.54 |
| `SumAt` (con `at()` comprobado) | 0.186 ms | 1.419 | 6.09 |
| sobrecoste de la comprobación | | 1.060 | **4.55** |

Con eso ya puedes razonar: ¿4.55 ciclos por elemento es razonable para validar tres
índices y calcular tres productos? No: eso debería costar mucho menos. Ahí está la
pista de que la estructura del código (dos pasadas, vectores, bucles no
desenrollables) pesa más que la aritmética.

Y aquí está la otra lección: **el mismo código, con otro compilador, cuesta
distinto**. En Linux/GCC el sobrecoste era 0.81 ciclos por elemento; en Windows/MSVC,
4.55. Cinco veces más. Por eso el techo de la mejora también cambia: 1.44x en Linux,
3.96x en Windows.

**Techo de la mejora:** `tiempo(camino_comprobado) / tiempo(camino_sin_comprobar)`.
Ninguna cifra por encima de eso es creíble sin cambiar el contrato de la API.

**Checkpoint:** la tabla de ciclos por elemento y el techo calculado.

---

## 4. Estación 3 — Predecir y diseñar

**Antes de tocar el código**, escribe:

- cuánto esperas ganar (un rango, no un número exacto) y por qué;
- el techo y el suelo de ruido;
- **cómo sabrás que te equivocaste**: los criterios de falsación.

Ejemplo de la predicción de este proyecto:

| Cambio | Efecto esperado | Fundamento |
|---|---|---|
| Fusionar validación + cálculo en una pasada | 1.35–1.60x | elimina una de las dos pasadas sobre los índices |
| Añadir overload con rango fijo (N constante) | 1.5–2.0x acumulado | desenrolla el bucle y no construye el `span` |
| Control `SumSpan` | 0.047 ± 0.002 ms | si se mueve, la máquina cambió |
| Criterio de falsación | si `SumAt` no baja de 0.150 ms, el modelo es falso | se dice así y no se maquilla |

Al diseñar, tres preguntas que siempre rinden:

1. **¿Qué es invariante?** Lo que no cambia dentro del bucle no debe recalcularse:
   punteros, tamaños, desplazamientos.
2. **¿Qué impide al compilador optimizar?** Bucles de longitud desconocida,
   `throw` dentro del bucle, indirecciones que no puede probar invariantes.
   Muchas veces no falta "una optimización": falta darle información.
3. **¿Qué es contrato y qué es implementación?** El contrato de errores (qué
   excepción y en qué orden) no se toca. Todo lo demás es negociable.

**Checkpoint:** predicción escrita y diff revisado **antes** de ejecutarlo.

---

## 5. Estación 4 y 5 — Verificar, medir y decidir

### 5.1 Verificar antes de medir

Si mides con un bug, el número es basura y no lo sabes. Orden obligatorio:

1. tests en Release;
2. tests en Debug (asserts activos, comprobaciones del STL en MSVC);
3. sanitizers donde existan (ASan + UBSan en Linux; `/fsanitize=address` en MSVC);
4. `format-check` y `clang-tidy` si tocas la biblioteca.

### 5.2 Medir

Misma máquina, mismo preset, mismo comando, cero cargas en paralelo (cierra
navegador, reproductores y cualquier cosa que use CPU en segundo plano; en
portátiles, plan de energía en alto rendimiento y **no lo cambies entre el antes y
el después**).

```text
antes:  5 repeticiones -> agregados -> JSON versionado + commit
después: ídem, mismo comando, misma sesión
```

### 5.3 Distinguir mejora real de ruido

Tres señales, en este orden:

1. **El `cv`.** Si el `cv` del benchmark que te importa sube mucho, la corrida está
   contaminada: repite antes de comparar.
2. **El control.** Si `SumSpan` se movió, la máquina cambió. No compares.
3. **Magnitud vs suelo de ruido.** Mide el suelo corriendo **dos veces el mismo
   binario**. En este proyecto: 0.5 % en Windows, 2.9 % en Linux. Una ganancia por
   debajo de eso no es una ganancia: es ruido.

Y la prueba determinista, si tienes Linux: **cuenta las instrucciones**. Callgrind
antes y después con la misma entrada y el mismo filtro:

- instrucciones bajan 20 % y tiempo 5 % → el cambio es real, pero se pierde en la
  cadena de dependencias. Dilo así, no como fracaso.
- instrucciones no se mueven → el compilador ya lo hacía solo. Revierte y documenta.

**El experimento controlado** —la alternativa sin perfilador—: mete en el **mismo
binario** las variantes que quieres comparar (ruta comprobada vieja, ruta
comprobada nueva, ruta sin comprobaciones) y mide las tres en la misma corrida.
Así la comparación no depende de la máquina, ni del día, ni del ruido térmico.

### 5.4 Decidir

| Observación | Conclusión |
|---|---|
| ganancia > ruido y control quieto | mejora real: se documenta con números |
| ganancia ≈ ruido | "no distinguible del ruido con 5 repeticiones": se dice tal cual |
| mejora en instrucciones pero no en tiempo | real pero irrelevante para el usuario: se dice |
| control se movió | la máquina cambió: se repite la medición, no la conclusión |
| nada se movió | reverts y se documenta el intento fallido (también es resultado) |

Y siempre, junto al número: **qué no se hizo y por qué**. Cambiar el benchmark para
que "gane", tocar SIMD sin medir el efecto de la alineación, o añadir una API
paralela para esquivar la comprobación no son optimizaciones: son trampas.

---

## 6. Trampas reales (todas nos costaron un build)

### 6.1 `-DCMAKE_CXX_FLAGS=/algo` reemplaza los flags por defecto

**Síntoma:** `warning C4530: se ha utilizado el controlador de excepciones de C++,
pero la semántica de desenredo no está habilitada` (con `/WX`, error).

**Causa:** `CMAKE_CXX_FLAGS` ya trae `/DWIN32 /D_WINDOWS /EHsc`. Al asignarlo desde
la línea de comandos lo pisas entero y desaparece `/EHsc` (y `/GR`).

**Arreglo:** no toques `CMAKE_CXX_FLAGS`. Añade flags a la variable de
**configuración** (`CMAKE_CXX_FLAGS_RELEASE`) o, mejor, desde el proyecto con
`target_compile_options`.

### 6.2 Una dependencia puede dejar vacía tu `CMAKE_CXX_FLAGS_RELEASE`

**Síntoma:** el build "Release" tarda raro, el benchmark tarda 4x más de lo
esperado, y en `build.ninja` los flags son `/Zi -std:c++20 -MD /W4 /permissive-`:
**sin `/O2` y sin `/DNDEBUG`**.

**Causa:** las comprobaciones de compilador que ejecuta Google Benchmark al
configurarse (`try_compile`) pueden dejar `CMAKE_CXX_FLAGS_RELEASE` vacía en la
caché de CMake.

**Detección:** `findstr /C:"CMAKE_CXX_FLAGS_RELEASE:STRING" build\win-bench\CMakeCache.txt`
y, sobre todo, `ninja -C build\win-bench -t commands | findstr bench_tensor`.

**Arreglo:** fijar la variable explícitamente al configurar (como en la sección 1.1)
y, si vuelve a vaciarse, fijar la optimización en el target:

```cmake
if(MSVC AND CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(autodiff_benchmarks PRIVATE /O2 /Ob2)
    target_compile_definitions(autodiff_benchmarks PRIVATE NDEBUG)
endif()
```

**Regla permanente:** antes de medir, imprime los flags reales. Un benchmark sin
`/O2` y con asserts es peor que no tener benchmark.

### 6.3 Las dependencias traen `/WX` (warnings as errors) activado

**Síntoma:** el build falla dentro de `_deps/googlebenchmark-build`, no en tu código.

**Causa:** Google Benchmark define `BENCHMARK_ENABLE_WERROR` en `ON` por defecto; con
un MSVC más nuevo que el que prueban sus mantenedores, cualquier warning suyo rompe
tu build.

**Arreglo:** `-DBENCHMARK_ENABLE_WERROR=OFF`. La política estricta de warnings se
aplica a tu código, no a las dependencias.

### 6.4 Otras trampas de medición

- **Perfilar en Debug o `-O0`:** números que no corresponden a producción.
- **Perfilar los cinco benchmarks a la vez:** el perfil deja de ser interpretable.
- **Un benchmark puede medir el asignador, no tu código.** Aquí `BM_TensorCreate`
  cuesta 0.130 ms en Windows y 0.005 ms en Linux con el mismo código: el heap de
  Windows devuelve las páginas al sistema entre iteraciones. Si un benchmark varía
  un 8 % entre dos corridas, no lo uses como control.
- **El compilador puede eliminar el cálculo entero.** De ahí `DoNotOptimize` y
  `ClobberMemory`; sin ellos no mides nada.
- **Predicciones cualitativas son frágiles.** "`FillSpan` estará cerca de `SumSpan`"
  falló en las dos plataformas (3.8x y 9x de diferencia). Predice **cocientes con
  rango** ("`SumAt/SumSpan` entre 3 y 5"), no órdenes cualitativos.
- **La primera ejecución tras enlazar está contaminada.** El antivirus escanea el
  `.exe` nuevo justo cuando arranca, y los benchmarks que caen dentro del escaneo
  salen inflados entre un 20 % y un 50 %. Descarta la primera corrida y repite el
  **proceso** dos o tres veces (no basta `--benchmark_repetitions`, que repite
  dentro del mismo proceso). Un control estable como `SumSpan` no detecta esto:
  puede salir limpio mientras las funciones con más código se ven afectadas.
- **Comparar binarios con distinto conjunto de benchmarks.** Añadir un benchmark
  cambia el layout del ejecutable y el inlineado de todo el TU; las diferencias de
  doble dígito que aparecen entonces no son del cambio que estudias. Si la
  comparación importa, mide las dos variantes **en el mismo binario**.
- **Cambiar de plataforma a mitad del experimento.** Vuelve a la regla 1.

---

## 7. Checklist de cierre de una optimización

- [ ] Perfil archivado y explicado (función, porcentaje, hipótesis con fecha).
- [ ] Modelo de coste: ciclos por elemento y techo calculado.
- [ ] Predicción escrita **antes** de tocar código, con criterios de falsación.
- [ ] Un cambio por medición, y diff revisado antes de ejecutar.
- [ ] Tests en Release y Debug; sanitizers donde existan; formato y tidy.
- [ ] Línea base "antes" y "después" versionadas, con máquina, flags y commit.
- [ ] Suelo de ruido medido en **esa** máquina, no heredado.
- [ ] Control que no debía moverse, y se movió poco.
- [ ] Número antes/después en el README, con metodología.
- [ ] Lo que **no** se hizo, y por qué.
- [ ] Explicable en voz alta en inglés, en cinco minutos, sin notas.

---

## 8. Resultados de este proyecto (para tenerlos a mano)

| Benchmark | Linux/GCC `-O3` | Windows/MSVC `/O2` |
|---|---:|---:|
| `BM_TensorCreate` | 0.005 ms | 0.130 ms |
| `BM_TensorCopy` | 0.014 ms | 0.141 ms |
| `BM_TensorFillSpan` | 0.012 ms | 0.005 ms |
| `BM_TensorSumSpan` | 0.046 ms | 0.047 ms |
| `BM_TensorSumAt` | 0.068 ms | 0.186 ms |
| `SumAt / SumSpan` | 1.44x | **3.96x** |

Tras el arreglo de la semana 8 (`AUTODIFF_INLINE` en los ayudantes de índice),
Windows vuelve a `SumAt` **0.186 ms** y `SumAtUnchecked` **0.130 ms** con el
control en 0.047 ms, y el objeto compilado no tiene ninguna instrucción `call`
a `flat_index` ni a `check_indices`. La verificación se repite copiando y
pegando el bloque de la §1.0.

Evidencia versionada:

- `benchmarks/results/2026-11-07-linux-gcc16-release.json`
- `benchmarks/results/2026-11-07-windows-msvc1944-release.json`
- `docs/benchmarking.md` — metodología de la suite
- `docs/checkpoints/SEMANA-8.md` — predicción, arreglo y medición de la Semana 8

---

## 9. Referencias

- Google Benchmark: <https://github.com/google/benchmark/blob/main/docs/user_guide.md>
- FlameGraph (Brendan Gregg): <https://github.com/brendangregg/FlameGraph>
- Callgrind / `callgrind_annotate`: <https://valgrind.org/docs/manual/cl-manual.html>
- `perf` y `perf_event_paranoid`: <https://www.kernel.org/doc/html/latest/admin-guide/perf-security.html>
- Very Sleepy: <https://github.com/VerySleepy/verysleepy>
- AMD uProf: <https://www.amd.com/en/developer/uprof.html>
