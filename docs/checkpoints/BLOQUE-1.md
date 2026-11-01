# Checkpoint del Bloque 1

Este documento recoge la evidencia del checkpoint de fin de las Semanas 1–4.
La parte de código se puede verificar con CI; la parte oral y la grabación son
evidencia personal y se enlazan aquí cuando existan.

## 1. Prueba de código

- [x] Compila y pasa tests en Linux (GCC), Debug y Release.
- [x] Compila y pasa tests con Clang en Linux.
- [x] Pasa tests con AddressSanitizer + UBSan.
- [x] `clang-format` aplicado; `format-check` en CI.
- [x] `clang-tidy` limpio y ejecutado en CI.
- [x] Tests con GoogleTest.
- [x] Casos límite cubiertos: escalar por defecto, tensor vacío, dimensión
      unitaria, índice fuera de rango y overflow de tamaño.
- [ ] Windows (MSVC) y matriz completa de CI: pendiente del primer push, porque
      todavía no se han creado commits.

Los tests concretos están en [`tests/test_tensor.cpp`](../../tests/test_tensor.cpp)
y [`tests/test_sanity.cpp`](../../tests/test_sanity.cpp). El workflow está en
[`.github/workflows/ci.yml`](../../.github/workflows/ci.yml).

## 2. Prueba de boca

Guion de 5 minutos en inglés: “How I set up a professional C++ project and why
each piece matters”.

1. Toolchain: GCC, Clang, MSVC, CMake, Ninja y por qué los presets.
2. Estructura del repositorio y separación `include/` / `src/` / `tests/`.
3. CI: Linux + Windows, Debug + Release, Clang y sanitizers.
4. Calidad: `clang-format`, `clang-tidy` y tests con GoogleTest.
5. Una decisión de diseño: `Tensor<T>` con strides row-major y `std::span`.

**Audio:** pendiente de grabar y archivar fuera del repositorio. Cuando exista,
añadir aquí el enlace.

## 3. Prueba de predicción

Predicción escrita antes de ejecutar: un tensor `1000 x 1000` de `double` usa
`1000 * 1000 * sizeof(double) = 8 000 000` bytes, es decir, 8 MB decimales o
7,63 MiB, más el overhead de los tres `std::vector` (shape, strides y storage).

Comprobación: el test `TensorGenericDtypes` y el cálculo de `size()` verifican
el número de elementos; el tamaño en bytes del almacenamiento es
`tensor.size() * sizeof(double)`.

## 4. Prueba de límite

El diseño actual es un tensor **denso, row-major y propietario**. No sirve para:

- Vistas no contiguas o transpuestas sin copiar, porque no existe una clase
  `View` que comparta `storage_` con otros strides.
- Broadcasting: no hay reglas para sumar formas compatibles.
- Tensores con allocator personalizado o memoria mapeada.
- Tipos distintos de `double`, `float` o `std::int32_t`.

Ese es el límite que se documenta en el checkpoint: para el motor de autodiff
del primer año el diseño es suficiente, pero no es una biblioteca de tensores
general.
