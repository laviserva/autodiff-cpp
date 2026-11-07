# Plantillas, deducción y `if constexpr`

Notas de la Semana 5. El objetivo no es memorizar sintaxis, sino entender cómo el
compilador deduce tipos y cómo usar esa información para escribir código genérico
sin duplicarlo.

## 1. Plantillas de función y de clase

Una plantilla de función deduce sus argumentos a partir de los parámetros:

```cpp
template <typename T>
constexpr bool same_type(T, T) {
    return true;
}

same_type(1, 2);       // T = int
same_type(1.0, 2.0);   // T = double
```

Una plantilla de clase se parametriza de forma explícita, o se deja deducir con
CTAD (*class template argument deduction*):

```cpp
Tensor<double> explicit_tensor({2, 3});
Tensor inferred({2, 3});  // T = double por el argumento por defecto
```

En el proyecto, `Tensor<T>` tiene `T = double` por defecto y un `static_assert`
que limita `T` a `double`, `float` o `std::int32_t`.

## 2. `auto`, `decltype` y deducción

`auto` deduce el tipo de una variable a partir de su inicializador. `decltype`
obtiene el tipo de una expresión sin evaluarla.

```cpp
const auto& shape = tensor.shape();
static_assert(std::is_same_v<decltype(shape),
                             const std::vector<std::size_t>&>);

static_assert(std::is_same_v<decltype(tensor.at(Idx2{0, 0})), double&>);
```

`auto` no es “sin tipo”: el compilador siempre conoce el tipo, pero lo deduce.
Eso es útil para tipos largos, iteradores y lambdas.

## 3. Especialización total y parcial

La especialización total fija todos los parámetros:

```cpp
template <typename T>
struct TensorTraits;  // plantilla primaria, sin definición

template <>
struct TensorTraits<double> {
    static constexpr DType dtype = DType::Float64;
};
```

La especialización parcial fija solo parte del patrón:

```cpp
template <typename T>
struct TensorTraits<Tensor<T>> {
    using Scalar = T;
};
```

En el proyecto no hace falta una jerarquía de especializaciones para tres tipos:
`dtype_of<T>()` usa `if constexpr`, que es más directo. La especialización se
usaría si mañana hubiera comportamientos realmente distintos por tipo, por
ejemplo un almacenamiento especializado para `std::int32_t`.

## 4. `if constexpr` frente a `enable_if`

`if constexpr` descarta la rama que no se cumple en tiempo de compilación:

```cpp
template <typename T>
constexpr DType dtype_of() noexcept {
    static_assert(std::is_same_v<T, double> ||
                      std::is_same_v<T, float> ||
                      std::is_same_v<T, std::int32_t>,
                  "dtype_of<T> only supports double, float or int32_t");

    if constexpr (std::is_same_v<T, double>) {
        return DType::Float64;
    } else if constexpr (std::is_same_v<T, float>) {
        return DType::Float32;
    } else {
        return DType::Int32;
    }
}
```

Con `enable_if`, la misma idea requiere tres sobrecargas o una condición en la
firma:

```cpp
template <typename T,
          std::enable_if_t<std::is_same_v<T, double>, int> = 0>
constexpr DType dtype_of() noexcept {
    return DType::Float64;
}
```

Para ramas simples, `if constexpr` gana porque:

- Se lee como un `if` normal.
- No obliga a repetir la firma tres veces.
- La rama descartada no se instancia.
- Los errores se entienden mejor.

`enable_if` sigue siendo útil para restringir sobrecargas y para APIs donde la
propia existencia de la función depende de una condición.

## 5. `static_assert` como documentación ejecutable

Un `static_assert` no es un comentario: el compilador lo comprueba.

```cpp
static_assert(dtype_size(DType::Float64) == sizeof(double),
              "Float64 must have the same size as double");

static_assert(std::is_nothrow_move_constructible_v<Tensor<T>>,
              "Tensor must not throw while moving");
```

En este proyecto se usan para:

- Verificar que `Tensor<T>` es copiable, movible y movible sin excepción.
- Verificar que el constructor no es implícito.
- Verificar que `DType` y los tamaños de `T` coinciden.
- Documentar el contrato del tipo sin costo en tiempo de ejecución.

## 6. Dónde se aplica en `Tensor<T>`

- `Tensor<T>` es la plantilla de clase.
- `dtype_of<T>()` es la plantilla de función que traduce un tipo C++ a `DType`.
- `if constexpr` decide el `DType` en tiempo de compilación.
- `static_assert` restringe los tipos válidos y documenta el contrato.
- `tests/test_tensor.cpp` prueba `double`, `float` y `std::int32_t`, y comprueba
  la deducción con `Tensor inferred({2, 3})` y `decltype`.

## 7. Preguntas de repaso

1. ¿Qué diferencia hay entre deducir `T` en una plantilla de función y usar
   CTAD en una plantilla de clase?
2. ¿Por qué `auto` no equivale a “tipo desconocido”?
3. ¿Cuándo `if constexpr` no basta y hace falta `enable_if` o conceptos?
4. ¿Qué garantiza un `static_assert` que no garantiza un comentario?
5. ¿Por qué la rama descartada de `if constexpr` no genera errores de
   compilación?
