#include <gtest/gtest.h>

TEST(Sanity, ArithmeticWorksInEveryBuildConfiguration) {
    const int a = 10;
    const int b = 20;

    EXPECT_EQ(a + b, 30);
}
