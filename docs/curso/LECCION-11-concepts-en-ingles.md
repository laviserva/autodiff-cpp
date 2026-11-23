# Lección 11 — Los concepts, explicados en inglés (5 min)

Entrada en inglés que pide el checkpoint de la Semana 9: **qué problema resuelven los
concepts**. Guion para ser hablado, con los mensajes reales de este repositorio.

| Parte | Duración objetivo | Palabras |
|---|---|---|
| 1 | 5 min | ~600 |

---

## Guion

Thank you. I will explain what problem C++20 concepts solve, using an example from my own
library.

**The problem starts with templates.** A template is not a class. It is a mould that the
compiler uses to generate a class. When I write `Tensor<double>`, the compiler generates a
class. When I write `Tensor<float>`, it generates another one. We call that instantiating the
template.

And a plain template does not care what you put in it. `template <typename T>` accepts
`double`, `float`, `std::string`, a pointer, another template — anything. The mould has no
opinion.

My `Tensor` only makes sense for numbers. It supports exactly three types: `double`, `float`,
and `std::int32_t`. So I need a way to say: only these three.

**Before C++20**, the only tool was `static_assert` inside the class. It works, and my
version had a hand-written message, which was clear. But it has a structural limitation that
matters more than the text: the assertion is evaluated *after* the compiler has started
instantiating the template. So by the time it fires, the compiler is already inside my class,
and the error is reported there — inside my header. The person reading the error is looking at
line 59 of a file they have never opened.

**A concept is a named test that the compiler applies to a type.** It is nothing more than
that. It takes a type, and it returns true or false. It exists only at compile time; it
generates no code and costs nothing at runtime.

Here is mine:

```cpp
template <typename T>
concept Numeric = std::same_as<T, double> || std::same_as<T, float> ||
                  std::same_as<T, std::int32_t>;
```

And I use it by replacing the word `typename`:

```cpp
template <Numeric T = double>
class Tensor { ... };
```

The `T` is still there. What changed is that `T` now has a requirement.

**Now the error message. And here I want to be honest, because the usual claim is
misleading.**

When I instantiate `Tensor<std::string>`, the old `static_assert` produced four lines, and
the concept produces ten. **The message is longer, not shorter.** So the benefit is not
length.

The benefit is *where* the error appears. With `static_assert`, the first line of the error
points inside `tensor.hpp`. With the concept, the first line points at the file and line where
I wrote `Tensor<std::string>`. And then the compiler explains why it failed: it tells me that
`Numeric<std::string>` is false because `std::string` is not `double`, and not `float`, and not
`int32_t`. Nobody wrote that explanation. The compiler derived it from the definition of the
concept, and it stays correct automatically when I change the constraint.

**But the real difference is mechanical, not cosmetic.**

A `static_assert` produces a hard error. The compiler must instantiate the template, discover
the problem from the inside, and abort. There is no way back.

A concept is evaluated **before** instantiation. A failed constraint does not mean "error" —
it means "this template does not apply to these arguments". And that is the key: if the
template does not apply, the compiler keeps looking.

That is what makes this possible:

```cpp
template <Numeric T>  void process(T value);   // for numbers
template <typename T> void process(T value);   // for anything else
```

With `static_assert` inside the first overload, passing a `std::string` would be a compilation
error, even though a valid alternative exists. With a concept, the compiler simply selects the
second overload.

**Three practical consequences.**

One. The constraint lives in the signature. Reading `template <Numeric T>` tells you what the
template accepts, without opening the body.

Two. The constraint can be queried. Other templates can ask whether an operation is valid for
a type, and branch accordingly. A `static_assert` cannot be queried; it can only abort.

Three, and this is the one I learned the hard way. **A concept gives you a single source of
truth.** My allowed-type list used to be written twice, once inside `Tensor` and once inside a
helper function. When I wrote the concept, I copied only one of the two lists, so my first
version silently rejected `std::int32_t` — a type the class supports. My own test suite caught
it, and the error message told me exactly which type failed and why.

That is the summary I would give a colleague: **a concept moves the check from inside the
template to the border of the template.** Because of that, the error lands where the mistake
is, the compiler can explain it, and the compiler is free to choose another overload instead
of giving up.

Thank you.

---

## Puntos que no puedes olvidar

1. Una plantilla es un molde; `template <typename T>` **no opina** sobre `T`.
2. Un `concept` es **una prueba con nombre sobre un tipo**: verdadero o falso, en compilación.
3. Se usa **sustituyendo `typename`** por el nombre del concept.
4. El mensaje **no es más corto**: fue de 4 a 10 líneas. El beneficio no es la longitud.
5. **Dónde** aparece el error: en tu línea, no dentro de la cabecera.
6. **Cuándo** se evalúa: antes de instanciar → el fallo es "no aplicable", no "error mortal".
7. Por eso permite **elegir otra sobrecarga**; un `static_assert` no puede.
8. Single source of truth: una definición en lugar de dos listas duplicadas.

---

## Vocabulario y pronunciación

| Inglés | Pronunciación aproximada | Español |
|---|---|---|
| concept | **KON**-sept | concept (restricción con nombre) |
| constraint | kun-**STRAYNT** | restricción |
| template | **TEM**-plit | plantilla |
| to instantiate | in-**STAN**-shee-ayt | instanciar |
| instantiation | in-stan-shee-**AY**-shun | instanciación |
| to satisfy a constraint | **SAT**-is-fy | cumplir una restricción |
| hard error | hard **ER**-or | error mortal (detiene la compilación) |
| overload resolution | **OH**-ver-lohd re-zuh-**LOO**-shun | resolución de sobrecargas |
| signature | **SIG**-nuh-cher | firma |
| single source of truth | — | única fuente de verdad |
| to derive | dih-**RYV** | deducir |
| compile time | kum-**PYL** tym | tiempo de compilación |

**Frases cortas que suenan profesionales:**

- "The message is longer, not shorter — that is not where the benefit is."
- "The check moved from inside the template to the border of the template."
- "A failed constraint is not an error; it means the template does not apply."
- "The compiler derived that explanation; I did not write it."

---

## Preguntas que te van a hacer

**"Are concepts just better error messages?"**
No. That is the common claim and it is misleading: the message in my case is longer. The real
changes are placement and timing — the error lands at the call site, and the check happens
before instantiation, which lets overload resolution continue.

**"Can a concept check values, not just types?"**
No. A concept is evaluated at compile time on types. It cannot know that a variable holds a
negative number. Values are a runtime concern.

**"Why not `enable_if`?"**
`enable_if` can also restrict templates, and it also participates in overload resolution. But
it is unreadable, it produces cryptic errors, and the constraint is buried in the return type
or in a default argument. A concept puts the same information in the signature, in readable
form.

**"Does a concept cost anything at runtime?"**
Nothing. It generates no code. It exists only while compiling.

**"What happens if a type satisfies two concepts?"**
The compiler prefers the more constrained overload if one constraint subsumes the other. If
the constraints are unrelated and both match, the call is ambiguous, and the compiler says so.

**"You said your first attempt rejected `int32_t`. How did you catch it?"**
My own test suite, `Tensor.GenericDtypes`, instantiates `Tensor<std::int32_t>`. The build
failed with `C7602` and named the concept and the type. That is the point of having tests that
are not only about runtime behaviour.

---

## Chuleta de números

| Dato | Valor |
|---|---|
| Tipos aceptados por `Tensor<T>` | **3**: `double`, `float`, `std::int32_t` |
| Líneas del error con `static_assert` | **4** |
| Líneas del error con `concept` | **10** |
| Código de error de `static_assert` | `C2338` |
| Código de error de concept incumplido | `C7602` |
| Dónde apuntaba el error antes | `tensor.hpp(59)` |
| Dónde apunta el error ahora | la línea del usuario |
| Coste en ejecución del concept | **cero** |
| Test que detectó el error | `Tensor.GenericDtypes` |
| Tests en verde tras el arreglo | **14/14** |

---

## Criterio de cierre

- [ ] Puedes decir el guion en 5 minutos, en voz alta, sin leer.
- [ ] Explicas la diferencia **cuándo** se evalúa cada uno, sin hablar de longitud del mensaje.
- [ ] Dices sin dudar que el mensaje salió **más largo**, no más corto.
- [ ] Contestas las seis preguntas.
- [ ] Puedes contar el error del `int32_t` como algo que te pasó a ti.
