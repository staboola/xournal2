#include <cmath>

#include <gtest/gtest.h>

#include "graph/engine/AxisTicks.h"

using namespace xoj::graph;

TEST(GraphAxisTicks, niceStep) {
    EXPECT_DOUBLE_EQ(niceStep(20, 10), 2);
    EXPECT_DOUBLE_EQ(niceStep(20, 4), 5);
    EXPECT_DOUBLE_EQ(niceStep(20, 20), 1);
    EXPECT_DOUBLE_EQ(niceStep(1, 10), 0.1);
    EXPECT_DOUBLE_EQ(niceStep(3000, 5), 500);
    EXPECT_DOUBLE_EQ(niceStep(0, 5), 1);  // degenerate
}

TEST(GraphAxisTicks, niceTicks) {
    auto t = niceTicks(-10, 10, 10);
    ASSERT_EQ(t.size(), 11u);
    EXPECT_DOUBLE_EQ(t.front(), -10);
    EXPECT_DOUBLE_EQ(t.back(), 10);
    EXPECT_EQ(t[5], 0.0);
    EXPECT_FALSE(std::signbit(t[5]));

    t = niceTicks(-0.35, 0.72, 10);
    ASSERT_FALSE(t.empty());
    EXPECT_NEAR(t.front(), -0.3, 1e-12);
    EXPECT_NEAR(t.back(), 0.7, 1e-12);
    for (double v: t) {
        EXPECT_GE(v, -0.35);
        EXPECT_LE(v, 0.72);
    }

    EXPECT_TRUE(niceTicks(1, 1, 10).empty());
    EXPECT_TRUE(niceTicks(2, 1, 10).empty());
}

TEST(GraphAxisTicks, minorStep) {
    EXPECT_DOUBLE_EQ(minorStep(1), 0.2);
    EXPECT_DOUBLE_EQ(minorStep(2), 0.5);
    EXPECT_DOUBLE_EQ(minorStep(5), 1);
    EXPECT_DOUBLE_EQ(minorStep(0.5), 0.1);
    EXPECT_DOUBLE_EQ(minorStep(20), 5);
}

TEST(GraphAxisTicks, formatTick) {
    EXPECT_EQ(formatTick(2, 2), "2");
    EXPECT_EQ(formatTick(-4, 2), "-4");
    EXPECT_EQ(formatTick(0.1 + 0.2, 0.1), "0.3");
    EXPECT_EQ(formatTick(-0.0, 1), "0");
    EXPECT_EQ(formatTick(-1e-17, 0.1), "0");
    EXPECT_EQ(formatTick(0.5, 0.5), "0.5");
    EXPECT_EQ(formatTick(1.5, 0.5), "1.5");
    EXPECT_EQ(formatTick(2.0, 0.5), "2");
    EXPECT_EQ(formatTick(0.25, 0.05), "0.25");
    EXPECT_EQ(formatTick(1500, 500), "1500");
    EXPECT_EQ(formatTick(2e6, 1e6), "2e6");
    EXPECT_EQ(formatTick(2.5e6, 5e5), "2.5e6");
    EXPECT_EQ(formatTick(-3e-5, 1e-5), "-3e-5");
    EXPECT_EQ(formatTick(2.5e-7, 5e-8), "2.5e-7");

    // Every tick of a typical axis is short and exact
    double step = niceStep(2, 10);
    for (double v: niceTicks(-1, 1, 10)) {
        auto s = formatTick(v, step);
        EXPECT_LE(s.size(), 4u) << s;
    }
}

TEST(GraphAxisTicks, formatNumber) {
    EXPECT_EQ(formatNumber(2.3000000000000003), "2.3");
    EXPECT_EQ(formatNumber(2.537), "2.537");
    EXPECT_EQ(formatNumber(-0.0), "0");
    EXPECT_EQ(formatNumber(-4), "-4");
    EXPECT_EQ(formatNumber(0.1 + 0.2), "0.3");
}
