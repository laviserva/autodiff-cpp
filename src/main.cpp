#include <iostream>

#ifndef BUILD_CONFIG
#define BUILD_CONFIG "desconocida"
#endif

#ifndef CXX_FLAGS_BASE
#define CXX_FLAGS_BASE ""
#endif

#ifndef CXX_FLAGS_CONFIG
#define CXX_FLAGS_CONFIG ""
#endif

int main() {
    std::cout << "=== Motor Autodiff C++ ===\n";

#ifdef _MSC_VER
    std::cout << "Compilador: Microsoft Visual C++ " << _MSC_VER << '\n';
#elif defined(__clang__)
    std::cout << "Compilador: Clang " << __clang_version__ << '\n';
#elif defined(__GNUC__)
    std::cout << "Compilador: GCC " << __GNUC__ << "." << __GNUC_MINOR__ << '\n';
#else
    std::cout << "Compilador: Desconocido\n";
#endif

    std::cout << "Estandar C++: " << __cplusplus << '\n';
    std::cout << "Configuracion: " << BUILD_CONFIG << '\n';
    std::cout << "Flags base: " << CXX_FLAGS_BASE << '\n';
    std::cout << "Flags de la configuracion: " << CXX_FLAGS_CONFIG << '\n';

    return 0;
}
