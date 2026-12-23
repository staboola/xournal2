#include <chrono>
#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "graph/engine/ExplicitSampler.h"
#include "graph/engine/Parser.h"

using namespace xoj::graph;

namespace {
const Viewport VP = Viewport::standard(400, 400);  // [-10, 10]^2

std::vector<Polyline> sampleY(std::string_view text, const Viewport& vp = VP) {
    SymbolTable symbols;
    auto r = parse(text, symbols);
    EXPECT_FALSE(r.error) << text;
    auto prog = Program::compile(*r.expr, symbols);
    std::vector<double> vars(symbols.size(), 0.0);
    return sampleExplicit(prog, SymbolTable::X, vars, vp.xMin, vp.xMax, vp);
}

size_t pointCount(const std::vector<Polyline>& lines) {
    size_t n = 0;
    for (const auto& l: lines) {
        n += l.size();
    }
    return n;
}

/// Largest vertical step between consecutive points
double maxStepY(const std::vector<Polyline>& lines) {
    double m = 0;
    for (const auto& l: lines) {
        for (size_t i = 0; i + 1 < l.size(); i++) {
            m = std::max(m, std::abs(l[i + 1].y - l[i].y));
        }
    }
    return m;
}

void expectInside(const std::vector<Polyline>& lines, const Viewport& vp = VP) {
    for (const auto& l: lines) {
        EXPECT_GE(l.size(), 2u);
        for (const auto& p: l) {
            EXPECT_GE(p.x, vp.xMin - 1e-9);
            EXPECT_LE(p.x, vp.xMax + 1e-9);
            EXPECT_GE(p.y, vp.yMin - 1e-9);
            EXPECT_LE(p.y, vp.yMax + 1e-9);
        }
    }
}
}  // namespace

TEST(GraphExplicitSampler, parabola) {
    auto lines = sampleY("x^2 - 4x + 3");
    ASSERT_EQ(lines.size(), 1u);
    expectInside(lines);
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(p.y, p.x * p.x - 4 * p.x + 3, 1e-6);
    }
    // Leaves the view at the top on both sides: y = 10 at x = 2 -+ sqrt(11)
    EXPECT_NEAR(lines[0].front().x, 2 - std::sqrt(11.0), 1e-3);
    EXPECT_NEAR(lines[0].back().x, 2 + std::sqrt(11.0), 1e-3);
    EXPECT_NEAR(lines[0].front().y, 10, 1e-9);
}

TEST(GraphExplicitSampler, sine) {
    auto lines = sampleY("sin(x)");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NEAR(lines[0].front().x, -10, 1e-5);
    EXPECT_NEAR(lines[0].back().x, 10, 1e-5);
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(p.y, std::sin(p.x), 1e-12);
    }
    EXPECT_LT(pointCount(lines), 2000u);
    // Smooth enough: no step larger than a few pixels
    EXPECT_LT(maxStepY(lines), 0.2);
}

TEST(GraphExplicitSampler, tangentHasNoVerticalConnectors) {
    auto lines = sampleY("tan(x)");
    expectInside(lines);
    // Poles at pi/2 + k pi for k = -3..2 inside [-10, 10]: 7 branches
    EXPECT_EQ(lines.size(), 7u);
    for (const auto& l: lines) {
        for (size_t i = 0; i + 1 < l.size(); i++) {
            // No segment jumps from the top of the view to the bottom
            EXPECT_FALSE(std::abs(l[i + 1].y - l[i].y) > 10) << l[i].x;
        }
    }
}

TEST(GraphExplicitSampler, hyperbola) {
    auto lines = sampleY("1/x");
    expectInside(lines);
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& l: lines) {
        for (size_t i = 0; i + 1 < l.size(); i++) {
            EXPECT_GE(l[i].x * l[i + 1].x, 0) << "segment through x = 0";
        }
    }
}

TEST(GraphExplicitSampler, floorHasNoRisers) {
    auto lines = sampleY("floor(x)");
    expectInside(lines);
    EXPECT_LT(maxStepY(lines), 1e-9);
    // One step per integer in [-10, 10)
    EXPECT_GE(lines.size(), 20u);
    EXPECT_LE(lines.size(), 21u);
}

TEST(GraphExplicitSampler, sqrtStartsAtZero) {
    auto lines = sampleY("sqrt(x)");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_LT(lines[0].front().x, 1e-6);
    EXPECT_GE(lines[0].front().x, 0);
    EXPECT_LT(lines[0].front().y, 1e-3);
    EXPECT_NEAR(lines[0].back().x, 10, 1e-5);
}

TEST(GraphExplicitSampler, lnReachesTheBottom) {
    auto lines = sampleY("ln(x)");
    ASSERT_EQ(lines.size(), 1u);
    expectInside(lines);
    // ln(x) = -10 at x = e^-10: the curve goes down to the edge of the view
    EXPECT_NEAR(lines[0].front().y, -10, 1e-6);
    EXPECT_NEAR(lines[0].front().x, std::exp(-10.0), 1e-6);
}

TEST(GraphExplicitSampler, sinOneOverXIsBounded) {
    auto start = std::chrono::steady_clock::now();
    auto lines = sampleY("sin(1/x)");
    auto elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_FALSE(lines.empty());
    EXPECT_LT(pointCount(lines), 100000u);
    EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 2000);
}

TEST(GraphExplicitSampler, cubeRootHasBothBranches) {
    auto lines = sampleY("x^(1/3)");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NEAR(lines[0].front().x, -10, 1e-5);
    EXPECT_NEAR(lines[0].front().y, -std::cbrt(10.0), 1e-5);
    EXPECT_NEAR(lines[0].back().y, std::cbrt(10.0), 1e-5);
    // Passes through the origin
    double closest = 1;
    for (const auto& p: lines[0]) {
        closest = std::min(closest, std::hypot(p.x, p.y));
    }
    EXPECT_LT(closest, 0.05);
}

TEST(GraphExplicitSampler, constant) {
    auto lines = sampleY("2");
    ASSERT_EQ(lines.size(), 1u);
    for (const auto& p: lines[0]) {
        EXPECT_DOUBLE_EQ(p.y, 2);
    }
    EXPECT_NEAR(lines[0].front().x, -10, 1e-5);
    EXPECT_NEAR(lines[0].back().x, 10, 1e-5);
}

TEST(GraphExplicitSampler, verticalLineForXEquals) {
    // x = 2 is sampled along y
    SymbolTable symbols;
    auto prog = Program::compile(*parse("2", symbols).expr, symbols);
    std::vector<double> vars(symbols.size(), 0.0);
    auto lines = sampleExplicit(prog, SymbolTable::Y, vars, VP.yMin, VP.yMax, VP, SampleAxis::Y);
    ASSERT_EQ(lines.size(), 1u);
    for (const auto& p: lines[0]) {
        EXPECT_DOUBLE_EQ(p.x, 2);
    }
    EXPECT_NEAR(lines[0].front().y, -10, 1e-5);
    EXPECT_NEAR(lines[0].back().y, 10, 1e-5);

    // x = y^2 (a parabola opening to the right)
    prog = Program::compile(*parse("y^2", symbols).expr, symbols);
    lines = sampleExplicit(prog, SymbolTable::Y, vars, VP.yMin, VP.yMax, VP, SampleAxis::Y);
    ASSERT_EQ(lines.size(), 1u);
    for (const auto& p: lines[0]) {
        EXPECT_NEAR(p.x, p.y * p.y, 1e-6);
    }
}

TEST(GraphExplicitSampler, undefinedEverywhere) {
    EXPECT_TRUE(sampleY("0/0").empty());
    EXPECT_TRUE(sampleY("sqrt(-1 - x^2)").empty());
    EXPECT_TRUE(sampleY("100").empty());  // outside the view
}

TEST(GraphExplicitSampler, steepButContinuous) {
    // A steep line is not mistaken for a jump
    auto lines = sampleY("1000x");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NEAR(lines[0].front().y, -10, 1e-6);
    EXPECT_NEAR(lines[0].back().y, 10, 1e-6);
}

TEST(GraphExplicitSampler, parameterSlot) {
    SymbolTable symbols;
    size_t a = symbols.add("a");
    auto prog = Program::compile(*parse("a x", symbols).expr, symbols);
    std::vector<double> vars(symbols.size(), 0.0);
    vars[a] = 0.5;
    auto lines = sampleExplicit(prog, SymbolTable::X, vars, VP.xMin, VP.xMax, VP);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NEAR(lines[0].back().y, 5, 1e-5);
}

TEST(GraphExplicitSampler, semicircleEndsOnTheAxis) {
    auto lines = sampleY("sqrt(4 - x^2)");
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_NEAR(lines[0].front().x, -2, 1e-6);
    EXPECT_NEAR(lines[0].back().x, 2, 1e-6);
    EXPECT_LT(lines[0].front().y, 1e-2);
    EXPECT_LT(lines[0].back().y, 1e-2);
}

TEST(GraphExplicitSampler, evenPole) {
    // Both sides go up to +infinity: two branches, nothing drawn across the pole
    auto lines = sampleY("1/(x-1)^2");
    expectInside(lines);
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& l: lines) {
        for (size_t i = 0; i + 1 < l.size(); i++) {
            EXPECT_GE((l[i].x - 1) * (l[i + 1].x - 1), 0);
        }
    }
}
