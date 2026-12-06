#include <cstddef>
#include <cstdint>
#include <new>
#include <span>
#include <vector>

#include <benchmark/benchmark.h>

#include "tensor.hpp"

// NOLINTBEGIN(readability-identifier-naming)

namespace {

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

Tensor<double> make_tensor(std::size_t filas, std::size_t columnas) {
    Tensor<double> tensor({filas, columnas});
    std::span<double> datos = tensor.span();
    for (std::size_t i = 0; i < datos.size(); ++i) {
        datos[i] = 1.0;
    }
    return tensor;
}

// Suma el tensor en el orden indicado. Se usa span() y no at(): aqui se mide
// memoria, no la aritmetica de indices. SetBytesProcessed cuenta bytes utiles,
// asi que con saltos el GB/s baja aunque el total sumado sea el mismo.
void medir_suma(benchmark::State& state, const Tensor<double>& tensor, std::size_t filas,
                std::size_t columnas, bool por_filas) {
    if (!tensor.is_contiguous()) {
        state.SkipWithError("el tensor de la prueba no es contiguo");
        return;
    }
    const std::span<const double> datos = tensor.span();

    for (auto _ : state) {
        double total = 0.0;
        if (por_filas) {
            for (std::size_t i = 0; i < filas; ++i) {
                for (std::size_t j = 0; j < columnas; ++j) {
                    total += datos[i * columnas + j]; // +1 en memoria
                }
            }
        } else {
            for (std::size_t j = 0; j < columnas; ++j) {
                for (std::size_t i = 0; i < filas; ++i) {
                    total += datos[i * columnas + j]; // +columnas en memoria
                }
            }
        }
        benchmark::DoNotOptimize(total);
    }

    state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(datos.size_bytes()));
    state.SetLabel(por_filas ? "por filas (+1)" : "por columnas (+columnas)");
}

// ---------------------------------------------------------------------------
// 1) Contiguo vs. con saltos, a tres tamanos
//    1 MiB cabe en L2; 8 MiB sale de L2 y cabe en L3; 128 MiB sale de L3.
// ---------------------------------------------------------------------------

const Tensor<double>& tensor_1mib() {
    static const Tensor<double> tensor = make_tensor(1024, 128);
    return tensor;
}

const Tensor<double>& tensor_8mib() {
    static const Tensor<double> tensor = make_tensor(1024, 1024);
    return tensor;
}

const Tensor<double>& tensor_128mib() {
    static const Tensor<double> tensor = make_tensor(4096, 4096);
    return tensor;
}

void BM_TensorSumRows_1MiB(benchmark::State& state) {
    medir_suma(state, tensor_1mib(), 1024, 128, true);
}

void BM_TensorSumCols_1MiB(benchmark::State& state) {
    medir_suma(state, tensor_1mib(), 1024, 128, false);
}

void BM_TensorSumRows_8MiB(benchmark::State& state) {
    medir_suma(state, tensor_8mib(), 1024, 1024, true);
}

void BM_TensorSumCols_8MiB(benchmark::State& state) {
    medir_suma(state, tensor_8mib(), 1024, 1024, false);
}

void BM_TensorSumRows_128MiB(benchmark::State& state) {
    medir_suma(state, tensor_128mib(), 4096, 4096, true);
}

void BM_TensorSumCols_128MiB(benchmark::State& state) {
    medir_suma(state, tensor_128mib(), 4096, 4096, false);
}

// ---------------------------------------------------------------------------
// 2) Coste de reservar: bloque nuevo vs. trozo de un pool
//
// El pool vive aqui y no en include/: es evidencia de medicion, no parte de la
// biblioteca. Si algun dia entra en la biblioteca, sera en la semana 14, con el
// numero de reservas por iteracion del grafo en la mano.
// ---------------------------------------------------------------------------

constexpr int kBloquesPorIteracion = 1000;

class PoolDeDoubles {
public:
    explicit PoolDeDoubles(std::size_t capacidad) : memoria_(capacidad) {}

    double* reserva(std::size_t elementos) {
        if (usado_ + elementos > memoria_.size()) {
            throw std::bad_alloc{};
        }
        double* trozo = memoria_.data() + usado_;
        usado_ += elementos;
        return trozo;
    }

    void libera_todo() noexcept { usado_ = 0; }

private:
    std::vector<double> memoria_;
    std::size_t usado_ = 0;
};

// Los dos benchmarks hacen el mismo trabajo observable: pedir memoria y hacer
// que la direccion escape, para que el compilador no pueda borrar la reserva.
void BM_AllocNaive(benchmark::State& state) {
    const std::size_t elementos = static_cast<std::size_t>(state.range(0));
    std::uintptr_t escape = 0;

    for (auto _ : state) {
        for (int bloque = 0; bloque < kBloquesPorIteracion; ++bloque) {
            std::vector<double> v(elementos);
            // DoNotOptimize dentro del bucle: sin esto el compilador ve que las
            // direcciones forman una progresion y borra el trabajo.
            benchmark::DoNotOptimize(v.data());
            escape += reinterpret_cast<std::uintptr_t>(v.data());
        }
    }

    benchmark::DoNotOptimize(escape);
    state.SetItemsProcessed(state.iterations() * kBloquesPorIteracion);
}

void BM_AllocPool(benchmark::State& state) {
    const std::size_t elementos = static_cast<std::size_t>(state.range(0));
    PoolDeDoubles pool(static_cast<std::size_t>(kBloquesPorIteracion) * elementos);
    std::uintptr_t escape = 0;

    for (auto _ : state) {
        // Como el backward: todo muere junto y el pool se reutiliza entero.
        pool.libera_todo();
        for (int bloque = 0; bloque < kBloquesPorIteracion; ++bloque) {
            double* trozo = pool.reserva(elementos);
            benchmark::DoNotOptimize(trozo);
            escape += reinterpret_cast<std::uintptr_t>(trozo);
        }
    }

    benchmark::DoNotOptimize(escape);
    state.SetItemsProcessed(state.iterations() * kBloquesPorIteracion);
}

} // namespace

BENCHMARK(BM_TensorSumRows_1MiB)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumCols_1MiB)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumRows_8MiB)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumCols_8MiB)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumRows_128MiB)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumCols_128MiB)->Unit(benchmark::kMillisecond);

BENCHMARK(BM_AllocNaive)->Arg(8)->Arg(1024)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_AllocPool)->Arg(8)->Arg(1024)->Unit(benchmark::kMicrosecond);

// NOLINTEND(readability-identifier-naming)
