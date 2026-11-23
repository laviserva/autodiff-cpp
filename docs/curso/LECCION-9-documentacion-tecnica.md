# Lección 9 — Documentación técnica que se sostiene

**Objetivo:** que cualquier afirmación de rendimiento de este repositorio pueda
ser **auditada por otra persona sin tu ayuda**: reproducida, refutada o
descartada.

**Principio rector:** un documento técnico no sirve para recordar lo que hiciste.
Sirve para que otro pueda **comprobar** lo que afirmas. Si no se puede comprobar,
no es documentación: es una opinión con formato.

---

## 9.1 Las cinco piezas de una afirmación de rendimiento

Toda cifra de rendimiento publicada aquí debe responder a cinco preguntas. Si
falta una, la cifra no vale.

| # | Pieza | Pregunta que responde | Ejemplo de este repo |
|---|---|---|---|
| 1 | **Qué se midió** | ¿qué operación, exactamente, y qué estaba dentro de la frontera medida? | `BM_TensorSumSpan`: `std::accumulate` sobre `std::span<const double>`, datos preparados fuera del bucle |
| 2 | **Dónde** | ¿qué máquina, CPU, frecuencia, sistema operativo? | AMD Ryzen 9 9950X3D, 4292 MHz nominal, L2 1 MiB/núcleo, L3 96 MiB |
| 3 | **Cómo** | ¿qué compilador, qué versión, qué flags **exactos**, qué comando? | MSVC 19.44.35229, `/MD /O2 /Ob2 /DNDEBUG /Zi` |
| 4 | **Números** | ¿antes y después, con dispersión y suelo de ruido? | `SumAt` 0.242 → 0.186 ms, control `SumSpan` 0.047 quieto |
| 5 | **Límites** | ¿qué **no** se hizo y por qué? ¿qué no cubre esta medición? | no se tocó SIMD; el tensor de 1 MiB cabe en L2, no extrapola a tensores grandes |

**La pieza 5 es la que separa a un técnico de un vendedor.** Un documento sin
límites declarados invita a que alguien aplique tus números donde no valen.

---

## 9.2 Auditoría del estado actual de la documentación

### Lo que está bien y no hay que tocar

| Documento | Estado | Por qué funciona |
|---|---|---|
| `docs/benchmarking.md` | **Sólido** | Tiene predicción registrada antes de la corrida, método, resultados, y la sección «por qué el compilador puede eliminar un benchmark» |
| `docs/profiling-y-optimizacion.md` | **Sólido** | Comandos copiables por plataforma, trampas reales con su diagnóstico, y la regla de las tres señales para distinguir mejora de ruido |
| `benchmarks/results/README.md` | **Sólido** | Documenta máquina, flags, commit y **advertencias por línea base**. El apartado sobre el JSON «fused» como registro de un intento retirado es exactamente la actitud correcta |
| `docs/checkpoints/SEMANA-8.md` | **Honesto** | Registra la predicción falsada, el diagnóstico del inlineado y la retirada del signo del −18 %. Es el documento más valioso del repositorio porque documenta un error |

### Lo que falta (lista de trabajo)

| Falta | Dónde va | Por qué importa |
|---|---|---|
| JSON de la línea base «después» del arreglo `AUTODIFF_INLINE` (`2026-11-08-windows-msvc1944-release-inline.json`) | `benchmarks/results/` + entrada en su `README.md` | Criterio de cierre de la Semana 8: sin línea base versionada, la mejora no tiene evidencia archivada |
| Entrada pública de rendimiento en `README.md` | `README.md` | Criterio de cierre de la Semana 8 |
| Entrada técnica en inglés | documento propio + enlace desde `README.md` | Criterio de cierre de la Semana 8 |
| `docs/profile-week7.md` | `docs/` | El checkpoint pide esa ruta; hoy la guía está en `refs/profile-week7.md`, que no es la ruta acordada |
| Flame graph **capturado** | `docs/profiles/` | El fichero actual es una reconstrucción a partir de los números de Callgrind, no una captura de una herramienta de muestreo. O se captura uno real, o se etiqueta explícitamente como reconstrucción |
| Respuesta a las preguntas abiertas de `SEMANA-8.md` §8 | `SEMANA-8.md` | Una de ellas ya tiene respuesta medida: «¿por qué `FillSpan` y `SumSpan` no están ni cerca?» |

### Avisos de precisión que conviene corregir

1. **`refs/profiles/week7-flamegraph-folded.txt` es una reconstrucción.** Se
   detecta por tres señales: el total es exactamente 10 000 muestras (los
   perfiladores reales no dan números redondos); las etiquetas son descriptivas
   (`Tensor<double>::at (inlined, tensor.hpp)`), no nombres de símbolo; y las
   proporciones no cuadran con el `callgrind_annotate` asociado (el bucle del
   benchmark figura con 14.34 % cuando Callgrind le atribuye 16.24 %). El
   artefacto auténtico es `week7-callgrind-annotate.txt`, y es excelente.
   **Acción:** o se captura un perfil nuevo con una herramienta de muestreo, o se
   renombra el fichero y su entrada para que diga «reconstrucción a partir de
   Callgrind».

2. **El suelo de ruido no se hereda.** `SEMANA-8.md` lo dice («suelo de ruido
   medido, no heredado») y después usa una cifra de otra sesión. El suelo de
   ruido se mide **en la sesión de la comparación**, corriendo dos veces el mismo
   binario.

---

## 9.3 Plantillas

### Plantilla A — Línea base (una línea de resultados nueva)

Se copia en `benchmarks/results/README.md` al añadir un JSON.

```markdown
## `<nombre-del-fichero>.json`

- **Fecha:** AAAA-MM-DD HH:MM.
- **Máquina:** CPU, núcleos/hilos, frecuencia nominal, tamaños de caché.
- **Sistema:** versión del SO.
- **Compilador:** versión exacta; flags de compilación y de enlazado.
- **Build:** tipo de build.
- **Commit base:** hash (y si el árbol estaba limpio o no).
- **Repeticiones:** N.
- **Tiempo mínimo por benchmark:** `Xs`.
- **Comando:**

  ```bat
  <comando exacto, copiable>
  ```

- **Salida:** ruta del JSON generado.
- **Suelo de ruido de esta sesión:** diferencia entre dos corridas del mismo
  binario, medida hoy.
- **Advertencias:** qué benchmarks de esta línea base no sirven como control y
  por qué.

### Resultados

| Benchmark | Media | Mediana | cv |
|---|---:|---:|---:|
| ... | ... | ... | ... |
```

### Plantilla B — Optimización (antes / después)

No basta con el número. Hacen falta las condiciones que lo hacen creíble.

```markdown
## Optimización: <qué se cambió, en una línea>

### Modelo de coste
- Elementos: N. Frecuencia de referencia: X MHz.
- Coste actual: Y ciclos por elemento.
- Techo de mejora: tiempo(comprobado) / tiempo(sin comprobar) = Zx.

### Predicción — escrita ANTES de medir
| Cambio | Efecto esperado | Fundamento |
|---|---|---|
| ... | rango cuantificado | ... |

**Criterios de falsación.** Si <resultado>, entonces <hipótesis> es falsa y se
dirá así sin maquillar.

### Controles
- Control que no debía moverse: `<benchmark>`, esperado `<valor>`.
- Suelo de ruido de esta sesión: `<%>`.

### Medición
| Benchmark | antes | después | Δ | veredicto |
|---|---:|---:|---:|---|

Evidencia: `<ruta del JSON>`.

### Lo que no se ganó
<explicación honesta de lo que no mejoró, o de lo que se probó y se revirtió>

### Lo que no se hizo y por qué
<lista>
```

### Plantilla C — Perfil

```markdown
## Perfil — <fecha>

- **Herramienta y versión:** <perf | callgrind | Very Sleepy | uProf>, versión.
- **Comando exacto:**
  ```bash
  <comando copiable>
  ```
- **Build:** tipo, flags, presencia de símbolos.
- **Artefacto:** ruta del perfil, del reporte de texto o del flame graph.

### Función identificada
- **Función:** `<nombre>`.
- **Coste propio:** `<%>` del total.
- **Coste acumulado:** `<%>`.

### Desglose por línea (si hay anotación)
| Qué hace | Líneas | Coste | % del total |
|---|---|---:|---:|

### Hipótesis — escrita antes de arreglar
<por qué creo que esta función es lenta, con mecanismo concreto>

### Aviso de lectura
- El coste atribuido a un **fichero de cabecera** indica código **inlineado**,
  no que el fichero sea lento.
- Un porcentaje de instrucciones **no** es un porcentaje de tiempo: las
  instrucciones miden trabajo, el tiempo mide espera.
```

---

## 9.4 Las cláusulas de honestidad

Normas que este repositorio ya sigue y que hay que mantener por escrito:

1. **No se cambia el benchmark para que gane.** Cambiar `BM_TensorSumAt` a
   `operator()` mediría otra cosa y destruiría el propósito del banco.
2. **No se cruzan plataformas.** Un «antes» de GCC/Linux no se compara con un
   «después» de MSVC/Windows.
3. **No se hereda el suelo de ruido.** Se mide en la sesión de la comparación.
4. **Se documenta lo que no se ganó.** Un intento revertido es un resultado, y
   de los útiles.
5. **«No distinguible del ruido» no es «no mejora».** Se escribe tal cual, sin
   redondear a favor.
6. **Se distingue medido de inferido.** Si algo es una hipótesis, se etiqueta
   como hipótesis. Si es una reconstrucción, se etiqueta como reconstrucción.
7. **Una cifra por encima del techo no es una mejora: es un experimento roto.**

---

## 9.5 Mapa: requisito del checkpoint → documento → sección

| Requisito | Documento | Sección |
|---|---|---|
| 5 benchmarks en CI con resultados versionados | `benchmarks/results/*.json` + su `README.md` | Plantilla A |
| Predicción de cuál es más lento, con tendencia acertada | `docs/benchmarking.md` | §2 y §5 |
| Explicar en inglés por qué el compilador elimina un benchmark | `docs/curso/LECCION-10-explicacion-en-ingles.md` | Parte 1 |
| `docs/profile-week7.md` con flame graph, función e hipótesis | `docs/profile-week7.md` | Plantilla C |
| Explicar en inglés propio vs. acumulado | `docs/curso/LECCION-10-explicacion-en-ingles.md` | Parte 2 |
| Documento de benchmarking con método, máquina y flags | `docs/benchmarking.md` | §3 y §4 |
| Mejora antes/después con metodología | `docs/checkpoints/SEMANA-8.md` | Plantilla B |
| Saber que una mejora es real y no ruido (10 min en inglés) | `docs/curso/LECCION-10-explicacion-en-ingles.md` | Parte 3 |

---

## 9.6 Criterio de cierre de la Lección 9

La lección está cerrada cuando:

- [ ] cada cifra publicada en `README.md` se puede rastrear a un JSON versionado;
- [ ] cada cifra anterior responde a las cinco piezas de §9.1;
- [ ] el flame graph está capturado de verdad **o** etiquetado como reconstrucción;
- [ ] `docs/profile-week7.md` existe en la ruta que pide el checkpoint;
- [ ] el suelo de ruido de cada comparación fue medido en esa misma sesión;
- [ ] existe una sección «lo que no se hizo y por qué» en cada informe de
      optimización.

---

## 9.7 Ver también

- [Perfilado y optimización](../profiling-y-optimizacion.md) — el método completo.
- [Benchmarking](../benchmarking.md) — método de la suite.
- [Resultados de benchmarks](../../benchmarks/results/README.md) — líneas base.
- [Checkpoint de la Semana 8](../checkpoints/SEMANA-8.md) — el caso de estudio.
