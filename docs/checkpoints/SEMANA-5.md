# Checkpoint de la Semana 5 — Plantillas y deducción

**Nivel exigido:** N2 — Fluido.
**Artefacto:** `Tensor<T>` genérico con tests para tres tipos.

## 1. Prueba de código

- [x] `Tensor<T>` compila y funciona con `double`, `float` y `std::int32_t`.
- [x] Los tests de los tres tipos pasan.
- [x] El test de deducción comprueba CTAD, `auto` y `decltype`.
- [x] `static_assert` documenta el contrato del tipo.

Comandos:

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Resultado local: **14/14 tests pasan**.

Evidencia:

- [`tests/test_tensor.cpp`](../../tests/test_tensor.cpp), tests `GenericDtypes` y
  `TemplateDeductionAndDecltype`.
- [`include/tensor.hpp`](../../include/tensor.hpp), `Tensor<T>` y `dtype_of<T>`.
- [`docs/templates.md`](../templates.md), notas de la semana.

## 2. Prueba de boca

Guion de 5 minutos en inglés:

1. **Template argument deduction:** how the compiler infers `T` from function
   arguments and how CTAD works for `Tensor`.
2. **`auto` and `decltype`:** why `auto` is not “no type”, and how `decltype`
   captures references and value categories.
3. **`if constexpr` vs. `enable_if`:** why `if constexpr` is clearer for simple
   compile-time branches, and when `enable_if` or concepts are still useful.
4. **`static_assert`:** how it turns comments into compile-time checks.
5. **Project example:** `Tensor<T>`, `dtype_of<T>` and the three supported
   scalar types.

Audio: pendiente de grabar y enlazar.

## 3. Preguntas de seguimiento

- What happens if you call `dtype_of<long double>()`?
- Why does `Tensor inferred({2, 3})` deduce `Tensor<double>`?
- What is the difference between a full specialization and a partial
  specialization?
- When would you choose `enable_if` instead of `if constexpr`?
- Why is the discarded branch of `if constexpr` not instantiated?

## 4. Criterio de cierre

La semana 5 se considera cerrada cuando:

- el test suite pasa para los tres tipos;
- puedes explicar la deducción y `if constexpr` en inglés durante 5 minutos;
- el audio está grabado y enlazado aquí.
