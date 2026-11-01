# Benchmarks

Este directorio queda versionado desde el Bloque 1 para que la estructura del
repositorio coincida con la del plan (`benchmarks/`).

La suite real empieza en el Bloque 2, cuando se instala Google Benchmark y se
escriben los primeros cinco benchmarks reproducibles. Hasta entonces este
archivo actúa como marcador de posición y evita que Git elimine el directorio.

Cuando se añadan benchmarks:

- Cada benchmark debe ser reproducible con un preset de CMake.
- Los resultados se archivan con fecha y configuración del compilador.
- Cada benchmark debe explicar qué mide y qué versión del código compara.
