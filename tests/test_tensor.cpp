#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "tensor.hpp"

using Idx2 = std::array<std::size_t, 2>;
using Idx3 = std::array<std::size_t, 3>;

TEST(Tensor, CreationAndStrides) {
    const Tensor<double> tensor({2, 3, 4});

    EXPECT_EQ(tensor.shape(), (std::vector<std::size_t>{2, 3, 4}));
    EXPECT_EQ(tensor.size(), 24U);
    EXPECT_EQ(tensor.ndim(), 3U);
    EXPECT_EQ(tensor.dtype(), DType::Float64);

    // Row-major: the last axis is contiguous.
    EXPECT_EQ(tensor.strides(), (std::vector<std::size_t>{12, 4, 1}));
}

TEST(Tensor, MultidimensionalAccess) {
    Tensor<double> tensor({2, 3, 4});
    tensor(Idx3{1, 2, 3}) = 42.0;

    EXPECT_DOUBLE_EQ(tensor(Idx3{1, 2, 3}), 42.0);
    EXPECT_DOUBLE_EQ(tensor.at(Idx3{1, 2, 3}), 42.0);
    // 1*12 + 2*4 + 3*1 = 23 -> last element.
    EXPECT_DOUBLE_EQ(tensor.data()[23], 42.0);
}

TEST(Tensor, CopyIsDeep) {
    Tensor<double> original({2, 3, 4});
    original(Idx3{0, 0, 0}) = 100.0;

    Tensor<double> copy = original;

    EXPECT_EQ(copy.shape(), original.shape());
    EXPECT_EQ(copy.strides(), original.strides());
    EXPECT_NE(copy.data().data(), original.data().data());
    EXPECT_DOUBLE_EQ(copy(Idx3{0, 0, 0}), 100.0);

    copy(Idx3{0, 0, 0}) = 999.0;
    EXPECT_DOUBLE_EQ(original(Idx3{0, 0, 0}), 100.0);
    EXPECT_DOUBLE_EQ(copy(Idx3{0, 0, 0}), 999.0);
}

TEST(Tensor, MoveStealsBuffer) {
    Tensor<double> original({2, 3, 4});
    original(Idx3{0, 0, 0}) = 77.0;
    const double* pointer = original.data().data();
    const auto strides = original.strides();

    Tensor<double> moved = std::move(original);

    // Moving does not copy the data: the new tensor keeps the same buffer.
    EXPECT_EQ(moved.data().data(), pointer);
    EXPECT_DOUBLE_EQ(moved(Idx3{0, 0, 0}), 77.0);
    EXPECT_EQ(moved.strides(), strides);

    // The moved-from object is valid but unspecified. Do not assert its size;
    // just prove it can be reused.
    original = Tensor<double>({2, 3});
    EXPECT_EQ(original.size(), 6U);
}

TEST(Tensor, DefaultConstructorIsScalar) {
    Tensor<double> tensor;

    EXPECT_EQ(tensor.ndim(), 0U);
    EXPECT_EQ(tensor.size(), 1U);
    EXPECT_TRUE(tensor.strides().empty());
    EXPECT_DOUBLE_EQ(tensor.at(std::span<const std::size_t>{}), 0.0);

    tensor(std::span<const std::size_t>{}) = 5.0;
    EXPECT_DOUBLE_EQ(tensor.at(std::span<const std::size_t>{}), 5.0);

    const Tensor<double> explicit_scalar(std::vector<std::size_t>{});
    EXPECT_EQ(tensor.ndim(), explicit_scalar.ndim());
    EXPECT_EQ(tensor.size(), explicit_scalar.size());
}

TEST(Tensor, EmptyDimension) {
    Tensor<double> tensor({3, 0});

    EXPECT_EQ(tensor.ndim(), 2U);
    EXPECT_EQ(tensor.size(), 0U);
    EXPECT_THROW(static_cast<void>(tensor.at(Idx2{0, 0})), std::out_of_range);
}

TEST(Tensor, SingletonDimensions) {
    Tensor<double> tensor({1, 5, 1});

    EXPECT_EQ(tensor.size(), 5U);
    EXPECT_EQ(tensor.strides(), (std::vector<std::size_t>{5, 1, 1}));

    tensor(Idx3{0, 4, 0}) = 3.5;
    EXPECT_DOUBLE_EQ(tensor.at(Idx3{0, 4, 0}), 3.5);
}

TEST(Tensor, AtValidation) {
    Tensor<double> tensor({2, 3});

    EXPECT_THROW(static_cast<void>(tensor.at(Idx3{0, 0, 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tensor.at(Idx2{2, 0})), std::out_of_range);
    EXPECT_THROW(static_cast<void>(tensor.at(Idx2{0, 3})), std::out_of_range);
}

TEST(Tensor, AtValidationOrder) {
    Tensor<double> tensor({2, 3});

    // Número de índices incorrecto Y un índice fuera de rango a la vez: el
    // contrato anterior comprobaba primero el número de índices, y la versión
    // de una sola pasada conserva ese orden. Este test fija el orden.
    EXPECT_THROW(static_cast<void>(tensor.at(Idx3{5, 0, 0})), std::invalid_argument);
}

TEST(Tensor, ConstructionOverflowThrows) {
    constexpr std::size_t max = std::numeric_limits<std::size_t>::max();

    EXPECT_THROW((Tensor<double>({max, 2})), std::overflow_error);
}

TEST(Tensor, ZeroDimensionDoesNotOverflow) {
    constexpr std::size_t max = std::numeric_limits<std::size_t>::max();

    EXPECT_NO_THROW((Tensor<double>({0, max, max})));
    const Tensor<double> tensor({0, max, max});
    EXPECT_EQ(tensor.size(), 0U);
}

TEST(Tensor, SpanViews) {
    Tensor<double> tensor({2, 2});

    std::span<double> writable = tensor.span();
    writable[3] = 9.0;
    EXPECT_DOUBLE_EQ(tensor.at(Idx2{1, 1}), 9.0);

    const Tensor<double>& constant = tensor;
    const std::span<const double> read_only = constant.span();
    EXPECT_EQ(read_only.size(), 4U);
    EXPECT_DOUBLE_EQ(read_only[3], 9.0);
}

template <typename T>
void check_generic_dtype(DType expected) {
    Tensor<T> tensor({2, 2});
    EXPECT_EQ(tensor.dtype(), expected);
    EXPECT_EQ(tensor.size(), 4U);

    tensor(Idx2{1, 1}) = static_cast<T>(7);
    EXPECT_EQ(tensor.at(Idx2{1, 1}), static_cast<T>(7));
}

TEST(Tensor, GenericDtypes) {
    check_generic_dtype<double>(DType::Float64);
    check_generic_dtype<float>(DType::Float32);
    check_generic_dtype<std::int32_t>(DType::Int32);
}

TEST(Tensor, TemplateDeductionAndDecltype) {
    // CTAD uses the default template argument T = double here.
    Tensor inferred({2, 3});
    static_assert(std::is_same_v<decltype(inferred), Tensor<double>>);
    static_assert(std::is_same_v<decltype(inferred.at(Idx2{0, 0})), double&>);

    const auto& shape = inferred.shape();
    static_assert(std::is_same_v<decltype(shape), const std::vector<std::size_t>&>);

    EXPECT_EQ(inferred.dtype(), DType::Float64);
    EXPECT_EQ(inferred.ndim(), 2U);
}

TEST(Tensor, IsContiguous) {
    Tensor<double> tensor({2, 3});
    EXPECT_TRUE(tensor.is_contiguous());
    EXPECT_EQ(tensor.strides(), (std::vector<std::size_t>{3, 1}));

    Tensor<double> cubo({2, 3, 4});
    EXPECT_TRUE(cubo.is_contiguous());

    Tensor<double> escalar; // rango 0
    EXPECT_TRUE(escalar.is_contiguous());

    Tensor<double> vacio({2, 0}); // dimension cero
    EXPECT_TRUE(vacio.is_contiguous());
}
