# Lección 10 — Las explicaciones en inglés (listas para decir en voz alta)

Este documento entrega **las tres entradas en inglés** que piden los checkpoints.
Los guiones están escritos para ser **hablados**, no leídos: frases cortas,
señalización explícita, y los números concretos de este repositorio.

**Cómo usarlo:** lee el guion dos veces en voz alta. Después dilo sin mirar, en
voz alta, cronometrado. Las tres partes están dimensionadas para caber en el
tiempo pedido con margen.

| Parte | Checkpoint que cubre | Duración objetivo | Palabras |
|---|---|---|---|
| 1 | Hilo A benchmarking: por qué el compilador elimina un benchmark | 5 min | ~600 |
| 2 | Hilo A perfilado: tiempo propio vs. acumulado | 5 min | ~550 |
| 3 | Semana 8: cómo supe que la mejora era real y no ruido | 10 min | ~850 |

---

# PARTE 1 — Why the compiler can eliminate your benchmark (5 min)

> **Objetivo:** explicar el mecanismo de eliminación, cómo lo verificaste, y por
> qué `DoNotOptimize` funciona — sin decir "es una función mágica".

## Guion

Thank you. Today I will explain why the compiler can delete a benchmark, and how
Google Benchmark prevents that.

Let me start with the problem. A benchmark measures an operation. But the
compiler does not know that. From the compiler's point of view, my benchmark
computes a value and then throws it away. A value that nobody reads is not
observable behaviour. So the optimiser is free to remove the whole computation.

This is not a compiler bug. It is the optimiser doing exactly its job. The
problem is that the work I wanted to measure no longer exists in the program.

I verified this on my own machine, with MSVC 19.44, at slash O2. I compiled two
functions. The first one sums a million numbers and discards the result. The
second one does exactly the same, but it passes the result to
`benchmark::DoNotOptimize`.

The compiled code for the first function contains a single instruction: return.
The loop does not exist. Not one addition survived. The second function kept the
loop, with four additions per iteration.

So if I had written that benchmark without the anchor, I would have reported a
tiny, stable, perfectly reproducible number. And that number would have been a
lie.

Now, how does `DoNotOptimize` work? It is simple, and it is worth understanding,
because it is not a magic flag.

`DoNotOptimize` takes the address of the value. It casts that address to a
volatile pointer, and it passes it to a function called `UseCharPointer`. That
function is declared in the header but defined in a different translation unit.
So the compiler cannot see what it does with the address. It has to assume the
worst: that the function might read the value.

And inside that function, the address is stored into a global volatile pointer.
A volatile store cannot be removed by the compiler, by the rules of the language.

So the chain is: the address escapes, therefore the value has to exist in memory,
therefore the computation that produces it has to run.

Notice what we did not do. We did not tell the compiler "do not optimise". We
gave it a reason to keep the computation. The preservation is a consequence, not
an order.

There is a second failure mode, and it is different. The compiler can also move
code. If a calculation produces the same result on every iteration, the optimiser
can hoist it out of the loop and compute it once. Then I would be measuring an
empty loop. For that, Google Benchmark provides `ClobberMemory`, which is a
compiler barrier: it prevents memory operations from being reordered across that
line.

I want to be precise about the difference. `DoNotOptimize` prevents removal.
`ClobberMemory` prevents movement. They solve different problems, and you have to
think about which one applies to your benchmark.

One more detail I find interesting. `ClobberMemory` compiles to nothing. I
checked the object file: it contains no instructions at all. It is pure
information for the compiler, and it has zero runtime cost.

To summarise: a benchmark is a program that computes something and throws it
away. That is exactly the pattern the optimiser is designed to delete.
`DoNotOptimize` makes the value observable, so the work survives. Without it, you
are measuring nothing, and your measurements will be beautifully stable and
completely meaningless.

## Puntos que no puedes olvidar

1. El compilador optimiza **comportamiento observable**, no intenciones.
2. Verificado en el binario: la función quedó en **una sola instrucción** (`ret`).
3. `DoNotOptimize` **no ordena** no optimizar: **escapa la dirección** del valor.
4. La función que recibe la dirección está en **otra unidad de traducción** → el compilador no ve su cuerpo.
5. Dentro, la dirección se guarda en un **`volatile`** → no se puede eliminar.
6. `ClobberMemory` ataca **otro** problema: movimiento, no borrado.

---

# PARTE 2 — Self time versus cumulative time (5 min)

> **Objetivo:** explicar el modelo de muestreo, las dos definiciones, la
> propiedad de que los propios suman 100 %, y el error de lectura clásico.

## Guion

Thank you. I will explain the difference between self time and cumulative time in
a profiler, and why confusing them leads to the wrong conclusion.

First, the sampling model. A sampling profiler does not instrument the program.
It interrupts it periodically, for example every millisecond, and records one
thing: which function is executing at that instant, together with the full call
stack.

If a function occupies eighty percent of the time, then approximately eighty
percent of the random samples will land inside it. The proportion of samples
converges to the proportion of time. That is how a flame graph is built: the
width of each box is the cost, and the boxes stacked above it are the call stack.

Now, when a sample lands inside a function, that function was called by
something. The stack might look like this: main, then the benchmark runner, then
my benchmark function, then `Tensor::at`, then the index helpers.

The sample counts once, but it belongs to every function on that stack.

So we define two numbers.

**Cumulative time**, or inclusive time, counts every sample where the function
appears anywhere on the stack, including samples taken deep inside functions it
called. It answers: how much of the total cost happened while this function was
on the stack?

**Self time**, or exclusive time, counts only the samples where the function
itself was executing, not its callees. It answers: how much work did this
function do with its own instructions?

And here is the key property. **Self times add up to exactly one hundred
percent. Cumulative times do not**: they overlap, because the same sample is
counted at every level of the stack.

In my profile, several functions show one hundred percent cumulative time at the
same moment: `main`, `RunSpecifiedBenchmarks`, and `DoOneRepetition` from Google
Benchmark. `DoOneRepetition` is the function that runs one repetition of a
benchmark: it creates the state, starts the timer, calls my benchmark, and stops
the timer.

Is `DoOneRepetition` the slowest function in my program? No. Its self time is
almost zero. It only orchestrates. If several functions all show one hundred
percent cumulative time, that is expected: they are nested, and the same work is
counted from several levels. It is a corridor, not a bottleneck.

So the reading rules are these.

To find where the time goes, **sort by self time**. That is the function actually
doing the work.

To find how a cost is reached, or where it enters the program, **look at
cumulative time**.

A function with high cumulative and low self is not guilty. It is a passage. A
function with high self time, and no child with high self time, is where the work
is.

In my profile the answer was clear: about eighty percent of the instructions came
from the inlined body of `Tensor::at`. And that brings up a trap worth
mentioning. The cost was attributed to a **header file**, `tensor.hpp`. That does
not mean the file is slow. It means the compiler inlined that code into my
benchmark loop, so the instructions are attributed to the source file they came
from. **A header file is not a thing that runs.**

To summarise: self time is work done here; cumulative time is total cost passing
through here. Self times sum to one hundred percent. Cumulative times overlap.
Sort by self to find the bottleneck, and use cumulative to understand the path.

## Puntos que no puedes olvidar

1. El perfilador **muestrea**: interrumpe y anota la pila completa.
2. Proporción de muestras **converge** a proporción de tiempo.
3. **Propio** = solo esa función. **Acumulado** = ella más lo que llama.
4. **Los propios suman 100 %. Los acumulados se solapan.**
5. Varias funciones pueden tener 100 % acumulado a la vez — es lo normal, están anidadas.
6. Para encontrar el culpable: ordenar por **propio**.
7. Coste atribuido a una **cabecera** = código **inlineado**, no un fichero lento.

---

# PARTE 3 — How I knew the improvement was real and not noise (10 min)

> **Objetivo:** explicar la cadena de evidencia completa, incluyendo el episodio
> en el que te equivocaste. La honestidad es la parte que convence.

## Guion

Thank you. I will explain how I convinced myself that a performance improvement
was real, and not statistical noise. This took me two attempts, and the first one
failed, which is why I want to tell the whole story.

**The change.** My validation function, `at`, checks array indices. The index
helpers were not being inlined by MSVC. I forced inlining on two small helpers,
and `SumAt` went from 0.242 to 0.186 milliseconds. That is about twenty-three
percent faster.

Now the question is: is that real, or was my machine simply faster that day?

And that is not a hypothetical worry. Benchmarks have noise. I measured the noise
floor on this machine by running the same binary, without recompiling, three
times. I got 0.193, 0.196 and 0.197 milliseconds for the same function. That is a
spread of about two percent.

And here is the detail that matters. One of those runs had a coefficient of
variation of 0.09 percent, which looks perfectly clean. And the next run still
moved by 1.6 percent.

So the first rule is this. **The coefficient of variation tells you how clean one
run was. It tells you nothing about how much the number moves between runs.**
Those are two different questions. A low cv is necessary, but it is not
sufficient.

I use three pieces of evidence, and I require all three.

**One. A control benchmark.** I keep a benchmark in the same binary that should
not change, because it does not use the code I modified. Here it is `SumSpan`,
which walks the same tensor with a contiguous scan. Through the whole experiment
it stayed at 0.047 milliseconds, with a cv of 0.38 percent. If my control had
moved, that would mean the machine changed, and my comparison would be invalid.
This single rule has saved more false conclusions than any statistic.

**Two. Magnitude against the noise floor.** Twenty-three percent is more than ten
times the two percent run-to-run spread I measured that day. So the signal is far
above the floor. A one percent result would not have been reportable on this
machine, and I would have said so instead of publishing it.

**Three, and this is the one that actually settles it: a causal mechanism verified
in the binary.** I did not only measure time. I opened the object file that the
linker used, with `dumpbin`, and I counted calls to the index helpers. Before the
change, the object contained nineteen call instructions to `flat_index`. After
the change, it contained zero. The compiler is not doing the call, because there
is no call in the code.

So my evidence is not just that the number went down. It is that the mechanism I
predicted — the removal of one function call per element — is present before and
absent after, verified in the compiled binary. **Time is noisy. Instruction-level
structure is not.**

**Why do I need all three?** Because earlier in the same project I made exactly
the mistake I am warning you about.

I had a hypothesis: fusing two passes over the indices into one should be faster.
I implemented it, and I measured a regression of eighteen percent. I wrote it up
as a regression, with a sign and everything.

It was wrong. The real cause was that adding a benchmark to the same file changed
the compiler's inlining decisions. The helper stopped being inlined, and the
object went from a small number of calls to nineteen. The function I claimed was
slower had not changed at all in its source code. The number changed because the
binary changed.

A control had stayed quiet through that whole episode, which is exactly why I
could eventually find the real explanation. Without the control, I would have had
no way to know that my *measurement* was trustworthy and my *interpretation* was
not.

So the lesson is this. **A benchmark number is not evidence on its own.** Evidence
is the number, plus a control that did not move, plus a magnitude above the
measured noise floor, plus a mechanism you can verify in the binary.

And a fourth thing, which is not technical. I have to be willing to write down
that I was wrong. The sign of minus eighteen percent is still in my checkpoint
document, marked as retracted. That is worth more than a clean success story,
because it is the reason I now trust the other numbers.

To summarise: measure the noise floor on the day. Keep a control that must not
move. Compare the magnitude to the floor. Verify the mechanism in the compiled
code. And when the data contradicts your prediction, say so.

Thank you.

## Puntos que no puedes olvidar

1. **`cv` ≠ suelo de ruido.** El `cv` mira dentro de una corrida; el suelo mira entre corridas.
2. El suelo de ruido se **mide hoy**, corriendo dos veces el mismo binario. No se hereda.
3. **Control** que no debía moverse: `SumSpan`, 0.047 fijo.
4. **Magnitud**: 23 % contra un suelo de ~2 %. Más de diez veces.
5. **Mecanismo verificado en el objeto**: 19 `call` → 0.
6. El episodio del −18 % retirado: el número cambió porque cambió el **binario**, no el código.
7. Una cifra por encima del **techo** (1.43x) es un experimento roto, no una mejora.

---

# Vocabulario y pronunciación

| Inglés | Pronunciación aproximada | Español |
|---|---|---|
| volatile | **VOL**-uh-tile | volátil (el compilador no puede eliminarlo) |
| cumulative | **KYOO**-myuh-luh-tiv | acumulado |
| inclusive / exclusive | in-**KLOO**-siv / eks-**KLOO**-siv | acumulado / propio |
| coefficient of variation | koh-uh-**FISH**-unt | coeficiente de variación |
| noise floor | noyz flor | suelo de ruido |
| run-to-run | run tu run | entre corridas |
| inlined | **IN**-lynd | inlineado |
| translation unit | trans-**LAY**-shun **YOO**-nit | unidad de traducción (un `.cpp` compilado) |
| object file | **OB**-jekt file | fichero objeto (`.obj`) |
| linker | **LINK**-er | enlazador |
| to discard | dis-**KARD** | descartar |
| to hoist | hoyst | sacar fuera del bucle |
| benchmark harness | **BENCH**-mark **HAR**-nis | el arnés / la infraestructura de benchmarks |
| ceiling | **SEE**-ling | techo (límite superior) |

**Frases que suenan profesionales y son cortas:**

- "Let me verify that in the binary." → *Déjame verificarlo en el binario.*
- "That is a measurement, not an interpretation." → *Eso es una medición, no una interpretación.*
- "The control did not move, so the machine did not change."
- "That number is below my noise floor, so I cannot claim it."

---

# Preguntas que te van a hacer (y respuestas cortas)

**"Why not just use `volatile` on the variable?"**
Because `volatile` on a local variable alone does not force the value to be
observable outside the function. `DoNotOptimize` escapes the address to another
translation unit, which the compiler cannot analyse. That is what makes the value
observable.

**"Why not compile with optimisation disabled?"**
Because then I would be measuring code that never runs in production. The
optimiser changes inlining, vectorisation and instruction selection. My numbers
have to come from the same flags I ship.

**"Do self times really sum to one hundred percent?"**
Yes. Every sample is counted exactly once as self time, in the function that was
executing. Cumulative times double-count across the stack, which is why several
functions can show one hundred percent at the same time.

**"What if the control benchmark moves?"**
Then the machine changed and the comparison is invalid. I do not interpret the
result at all; I re-run the measurement. The control decides whether the
measurement is usable, not whether the change was good.

**"How many repetitions do you use?"**
Five, with an aggregated median and a coefficient of variation, plus two runs of
the same binary to establish the noise floor of that session.

**"Can you convert instruction counts to time?"**
No. Instructions measure work; time measures waiting. Two versions can execute
the same number of instructions and take very different times, depending on
dependency chains and memory behaviour. That is why I use both instruments.

**"Why not SIMD?"**
Because it is the next step, and it would be optimising without data. The profile
showed the cost was in loop overhead over three indices, not in arithmetic
throughput. I fixed what the data pointed at.

---

# Chuleta de números (memorízalos)

| Dato | Valor |
|---|---|
| Tensor de los benchmarks | 32 × 64 × 64 = 131 072 `double` = **1 MiB** |
| Benchmarks en la suite | **6** |
| CPU | AMD Ryzen 9 9950X3D, **4292 MHz** nominal |
| Caché | L1d 48 KiB, L2 **1 MiB/núcleo**, L3 96 MiB |
| Compilador de medición | MSVC **19.44**, `/MD /O2 /Ob2 /DNDEBUG /Zi` |
| `SumSpan` (control) | **0.047 ms**, cv ~0.4 % |
| `SumAt` antes del arreglo | **0.242 ms** |
| `SumAt` después del arreglo | **0.186 ms** → **+23 %** |
| `SumAtUnchecked` después | **0.130 ms** (techo: **1.43x**) |
| Suelo de ruido medido | **~2 %** (`SumAt`: 0.193 / 0.196 / 0.197) |
| `call` a los ayudantes antes/después | **19 → 0** |
| Callgrind | **44 190 050** instrucciones; **80.22 %** en la ruta de `at()` |
| Desglose: los dos bucles `for` | **46.28 %** del total |
| Instrucciones por acceso a `at()` | **270** (frente a 9 operaciones útiles) |

---

# Criterio de cierre de la Lección 10

- [ ] Puedes decir la Parte 1 en 5 minutos, en voz alta, sin leer.
- [ ] Puedes decir la Parte 2 en 5 minutos, en voz alta, sin leer.
- [ ] Puedes decir la Parte 3 en 10 minutos, en voz alta, sin leer.
- [ ] Contestas las siete preguntas sin dudar.
- [ ] Recitas la chuleta de números sin mirar.
- [ ] En la Parte 3 dices **el error del −18 %** sin intentar disimularlo.

El último punto es el que decide si la entrada es técnica o publicitaria.
