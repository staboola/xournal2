#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "graph/engine/Equation.h"
#include "graph/engine/MarchingSquares.h"

using namespace xoj::graph;

namespace {
const Viewport VP = Viewport::standard(400, 400);  // [-10, 10]^2

std::vector<Polyline> trace(std::string_view text, const Viewport& vp = VP, ImplicitOptions options = {}) {
    SymbolTable symbols;
    auto eq = Equation::parse(text, symbols);
    EXPECT_EQ(eq.kind, Equation::Kind::Implicit) << text;
    if (!eq.expr) {
        return {};
    }
    auto prog = Program::compile(*eq.expr, symbols);
    std::vector<double> vars(symbols.size(), 0.0);
    return traceImplicit(prog, vars, vp, options);
}

bool isClosed(const Polyline& l) { return l.size() > 3 && l.front() == l.back(); }
}  // namespace

TEST(GraphMarchingSquares, circle) {
    auto lines = trace("x^2 + y^2 = 4");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_TRUE(isClosed(lines[0]));
    EXPECT_GT(lines[0].size(), 50u);
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(std::hypot(p.x, p.y), 2, 1e-2);
    }
}

TEST(GraphMarchingSquares, ellipse) {
    auto lines = trace("x^2/9 + y^2/4 = 1");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_TRUE(isClosed(lines[0]));
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(p.x * p.x / 9 + p.y * p.y / 4, 1, 1e-2);
    }
}

TEST(GraphMarchingSquares, hyperbolaHasTwoBranches) {
    auto lines = trace("xy = 1");
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& l: lines) {
        EXPECT_FALSE(isClosed(l));
        for (const auto& p: l) {
            EXPECT_NEAR(p.x * p.y, 1, 2e-2);
            EXPECT_GT(std::hypot(p.x, p.y), 1);
        }
    }
}

TEST(GraphMarchingSquares, ellipticCurveHasTwoComponents) {
    auto lines = trace("y^2 = x^3 - x");
    ASSERT_EQ(lines.size(), 2u);
    int closed = int(isClosed(lines[0])) + int(isClosed(lines[1]));
    EXPECT_EQ(closed, 1);  // the oval in -1 <= x <= 0, and the open branch for x >= 1
    for (const auto& l: lines) {
        for (const auto& p: l) {
            if (isClosed(l)) {
                EXPECT_LE(p.x, 0.01);
                EXPECT_GE(p.x, -1.01);
            } else {
                EXPECT_GE(p.x, 0.99);
            }
        }
    }
}

TEST(GraphMarchingSquares, lemniscateThroughSaddle) {
    auto lines = trace("(x^2+y^2)^2 = 4(x^2-y^2)");
    ASSERT_FALSE(lines.empty());
    EXPECT_LE(lines.size(), 2u);
    double closest = 1;
    double maxX = 0;
    for (const auto& l: lines) {
        for (const auto& p: l) {
            double r2 = p.x * p.x + p.y * p.y;
            EXPECT_NEAR(r2 * r2, 4 * (p.x * p.x - p.y * p.y), 0.05);
            closest = std::min(closest, std::hypot(p.x, p.y));
            maxX = std::max(maxX, std::abs(p.x));
        }
    }
    EXPECT_LT(closest, 0.1);     // reaches the saddle at the origin
    EXPECT_NEAR(maxX, 2, 1e-2);  // and the tips at (+-2, 0)
}

TEST(GraphMarchingSquares, noFalseSegmentAtPoles) {
    auto lines = trace("y - 1/x = 0");
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& l: lines) {
        for (const auto& p: l) {
            EXPECT_GT(std::abs(p.x), 0.05);
            EXPECT_NEAR(p.y, 1 / p.x, 0.05 * std::max(1.0, std::abs(p.y)));
        }
    }

    // tan has poles at pi/2 + k pi
    lines = trace("y - tan(x) = 0");
    for (const auto& l: lines) {
        for (const auto& p: l) {
            EXPECT_NEAR(p.y, std::tan(p.x), 0.1 * std::max(1.0, std::abs(p.y)));
        }
    }
}

TEST(GraphMarchingSquares, empty) {
    EXPECT_TRUE(trace("x^2 + y^2 = -1").empty());
    EXPECT_TRUE(trace("x^2 + y^2 = 10000").empty());  // outside the view
}

TEST(GraphMarchingSquares, smallLoopIsFound) {
    // A circle much smaller than a base cell is found thanks to the refinement of cells with small |F|
    ImplicitOptions coarse;
    coarse.cellPx = 20;  // 1 unit per cell
    coarse.refineLevels = 3;
    auto lines = trace("x^2 + y^2 = 0.09", VP, coarse);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_TRUE(isClosed(lines[0]));
}

TEST(GraphMarchingSquares, lineThroughView) {
    auto lines = trace("x + y = 1");
    ASSERT_EQ(lines.size(), 1u);
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(p.x + p.y, 1, 1e-9);
    }
    // Crosses the whole view: both ends are on the border of the grid, outside the view
    for (const auto& p: {lines[0].front(), lines[0].back()}) {
        EXPECT_GE(std::max(std::abs(p.x), std::abs(p.y)), 10);
    }
}
