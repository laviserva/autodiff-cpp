#include <array>
#include <cstddef>
#include <numeric>
#include <span>

#include <benchmark/benchmark.h>

#include "tensor.hpp"

// NOLINTBEGIN(readability-identifier-naming)

namespace {

using Index3 = std::array<std::size_t, 3>;

constexpr std::size_t kDepth = 32;
constexpr std::size_t kRows = 64;
constexpr std::size_t kCols = 64;

Tensor<double> make_tensor() {
    Tensor<double> tensor({kDepth, kRows, kCols});
    std::span<double> values = tensor.span();
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = static_cast<double>(i);
    }
    return tensor;
}

const Tensor<double>& source_tensor() {
    static const Tensor<double> source = make_tensor();
    return source;
}

void BM_TensorCreate(benchmark::State& state) {
    for (auto _ : state) {
        Tensor<double> tensor({kDepth, kRows, kCols});
        benchmark::DoNotOptimize(tensor.data().data());
    }
}

void BM_TensorCopy(benchmark::State& state) {
    const Tensor<double>& source = source_tensor();
    for (auto _ : state) {
        // The copy is the operation being measured.
        Tensor<double> copy = source; // NOLINT(performance-unnecessary-copy-initialization)
        benchmark::DoNotOptimize(copy.data().data());
    }
}

void BM_TensorFillSpan(benchmark::State& state) {
    Tensor<double> tensor({kDepth, kRows, kCols});
    std::span<double> values = tensor.span();

    for (auto _ : state) {
        for (double& value : values) {
            value = 1.0;
        }
        benchmark::ClobberMemory();
    }
}

void BM_TensorSumSpan(benchmark::State& state) {
    const Tensor<double>& source = source_tensor();
    const std::span<const double> values = source.span();

    for (auto _ : state) {
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        benchmark::DoNotOptimize(sum);
    }
}

void BM_TensorSumAt(benchmark::State& state) {
    const Tensor<double>& source = source_tensor();

    for (auto _ : state) {
        double sum = 0.0;
        for (std::size_t i = 0; i < kDepth; ++i) {
            for (std::size_t j = 0; j < kRows; ++j) {
                for (std::size_t k = 0; k < kCols; ++k) {
                    sum += source.at(Index3{i, j, k});
                }
            }
        }
        benchmark::DoNotOptimize(sum);
    }
}

// El mismo recorrido, por la ruta sin comprobaciones (operator()). Es el techo
// de la mejora: si SumAt llegara a costar esto, ya no quedaría nada que ganar
// sin cambiar el contrato de at(). Se llama con std::span explícito para que la
// medición no dependa de qué sobrecarga elige la resolución de sobrecargas.
void BM_TensorSumAtUnchecked(benchmark::State& state) {
    const Tensor<double>& source = source_tensor();

    for (auto _ : state) {
        double sum = 0.0;
        for (std::size_t i = 0; i < kDepth; ++i) {
            for (std::size_t j = 0; j < kRows; ++j) {
                for (std::size_t k = 0; k < kCols; ++k) {
                    const Index3 index{i, j, k};
                    sum += source(std::span<const std::size_t>{index});
                }
            }
        }
        benchmark::DoNotOptimize(sum);
    }
}

} // namespace

BENCHMARK(BM_TensorCreate)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorCopy)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorFillSpan)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumSpan)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumAt)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_TensorSumAtUnchecked)->Unit(benchmark::kMillisecond);

BENCHMARK_MAIN();

// NOLINTEND(readability-identifier-naming)
