# Toolchain del proyecto

Este documento es la evidencia de la Semana 1: qué herramientas necesita el
proyecto, cómo comprobarlas y qué se considera una instalación válida.

## Mínimos

| Herramienta | Mínimo | Comprobación |
|---|---|---|
| CMake | 3.25 | `cmake --version` |
| Compilador Linux | GCC 12 o Clang 15, con C++20 | `g++ --version` / `clang++ --version` |
| Compilador Windows | MSVC 2022 o superior (v143+) | `cl` en una Developer Command Prompt |
| Ninja | 1.10 (necesario en Windows; opcional en Linux) | `ninja --version` |
| clang-format | 15 | `clang-format --version` |
| clang-tidy | 15 | `clang-tidy --version` |
| Depurador Linux | gdb o lldb | `gdb --version` / `lldb --version` |
| Depurador Windows | Visual Studio Debugger | menú Debug de Visual Studio |

## Verificación local

```bash
cmake --version
ninja --version
g++ --version
clang++ --version
clang-format --version
clang-tidy --version
gdb --version        # o lldb --version
```

En Windows, abre una Developer Command Prompt y comprueba:

```bat
cl
cmake --version
```

## Build reproducible

Linux/macOS:

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Windows (MSVC + Ninja, x64):

```bat
cmake --preset release-windows
cmake --build --preset release-windows
ctest --preset release-windows
```

Ejecuta estos comandos desde una Developer Command Prompt (o equivalente) para que
`cl.exe` esté en `PATH`. CI configura ese entorno con `ilammy/msvc-dev-cmd`.

Para comprobar Clang en Linux:

```bash
CC=clang CXX=clang++ cmake --preset release
cmake --build --preset release
ctest --preset release
```

Para comprobar Ninja en Linux:

```bash
cmake --preset ninja
cmake --build --preset ninja
ctest --preset ninja
```

## Dependencias de terceros

Todavía no hay dependencias de producción. GoogleTest se obtiene con
`FetchContent` para los tests, así que no hace falta vcpkg ni Conan en este
punto del plan. Cuando aparezca la primera dependencia de producción, se
documentará aquí el manifiesto y el comando de instalación.

## Calidad

```bash
cmake --preset release
cmake --build --preset release --target format-check
cmake --preset release -DAUTODIFF_ENABLE_CLANG_TIDY=ON -DAUTODIFF_WARNINGS_AS_ERRORS=ON
cmake --build --preset release
```

`format-check` falla si algún archivo no está formateado. El build con
`AUTODIFF_ENABLE_CLANG_TIDY=ON` ejecuta `clang-tidy` sobre los targets del
proyecto y falla si encuentra un aviso, porque `.clang-tidy` configura
`WarningsAsErrors: '*'`.
