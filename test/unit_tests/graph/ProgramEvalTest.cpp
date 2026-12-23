#include <cmath>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "graph/engine/Parser.h"
#include "graph/engine/Program.h"

using namespace xoj::graph;

namespace {
Program compileText(std::string_view text, const SymbolTable& symbols = SymbolTable()) {
    auto r = parse(text, symbols);
    EXPECT_FALSE(r.error) << text;
    if (!r.expr) {
        return Program();
    }
    return Program::compile(*r.expr, symbols);
}

double evalAt(std::string_view text, double x, double y = 0) {
    std::vector<double> vars{x, y};
    return compileText(text).eval(vars);
}
}  // namespace

TEST(GraphProgramEval, arithmetic) {
    EXPECT_DOUBLE_EQ(evalAt("x^2 - 4x + 3", 2), -1);
    EXPECT_DOUBLE_EQ(evalAt("x^2 - 4x + 3", 3), 0);
    EXPECT_DOUBLE_EQ(evalAt("-x^2", 3), -9);
    EXPECT_DOUBLE_EQ(evalAt("2^3^2", 0), 512);
    EXPECT_DOUBLE_EQ(evalAt("2^-x", 1), 0.5);
    EXPECT_DOUBLE_EQ(evalAt("(x-1)(x+2)", 2), 4);
    EXPECT_DOUBLE_EQ(evalAt("x y", 2, 5), 10);
    EXPECT_DOUBLE_EQ(evalAt("5!", 0), 120);
    EXPECT_DOUBLE_EQ(evalAt("|x - 5|", 2), 3);
    EXPECT_DOUBLE_EQ(evalAt("x^3", -2), -8);
}

TEST(GraphProgramEval, functions) {
    EXPECT_NEAR(evalAt("sin(pi/2)", 0), 1, 1e-15);
    EXPECT_NEAR(evalAt("2 sin x cos x", 0.3), std::sin(0.6), 1e-15);
    EXPECT_NEAR(evalAt("sin^2 x + cos^2 x", 1.234), 1, 1e-15);
    EXPECT_DOUBLE_EQ(evalAt("ln(e^2)", 0), 2);
    EXPECT_DOUBLE_EQ(evalAt("log(1000)", 0), 3);
    EXPECT_DOUBLE_EQ(evalAt("log_2 8", 0), 3);
    EXPECT_DOUBLE_EQ(evalAt("log2(8)", 0), 3);
    EXPECT_DOUBLE_EQ(evalAt("max(1, x, 3)", 7), 7);
    EXPECT_DOUBLE_EQ(evalAt("min(4, x, 3)", 7), 3);
    EXPECT_DOUBLE_EQ(evalAt("mod(-1, 3)", 0), 2);
    EXPECT_DOUBLE_EQ(evalAt("nCr(5, 2)", 0), 10);
    EXPECT_DOUBLE_EQ(evalAt("floor(x)", -1.5), -2);
    EXPECT_DOUBLE_EQ(evalAt("sign(x)", -3), -1);
    EXPECT_NEAR(evalAt("atan2(y, x)", -1, 0), std::numbers::pi, 1e-15);
    EXPECT_NEAR(evalAt("sin^-1(x)", 1), std::numbers::pi / 2, 1e-15);
}

TEST(GraphProgramEval, undefined) {
    EXPECT_TRUE(std::isnan(evalAt("sqrt(x)", -1)));
    EXPECT_TRUE(std::isnan(evalAt("ln(x)", -1)));
    EXPECT_TRUE(std::isnan(evalAt("0/0", 0)));
    EXPECT_TRUE(std::isinf(evalAt("1/x", 0)));
    EXPECT_TRUE(std::isnan(evalAt("x^0.5", -4)));
    EXPECT_TRUE(std::isnan(evalAt("(-3)!", 0)));
    EXPECT_TRUE(std::isnan(Program().eval(std::vector<double>{1, 2})));
}

TEST(GraphProgramEval, oddRoots) {
    EXPECT_NEAR(evalAt("x^(1/3)", -8), -2, 1e-14);
    EXPECT_NEAR(evalAt("x^(1/3)", 8), 2, 1e-14);
    EXPECT_NEAR(evalAt("x^(2/3)", -8), 4, 1e-14);
    EXPECT_NEAR(evalAt("x^(-1/3)", -8), -0.5, 1e-14);
    EXPECT_NEAR(evalAt("x^(2/6)", -8), -2, 1e-14);  // reduced to 1/3
    EXPECT_NEAR(evalAt("x^(3/5)", -32), -8, 1e-13);
    EXPECT_NEAR(evalAt("x^(4/2)", -3), 9, 1e-14);  // an integer power
    EXPECT_TRUE(std::isnan(evalAt("x^(1/2)", -4)));
    // A constant base is folded with the same rules
    EXPECT_NEAR(evalAt("(-8)^(1/3)", 0), -2, 1e-14);
}

TEST(GraphProgramEval, constantFolding) {
    auto p = compileText("2*3 + sin(0) + pi - pi");
    EXPECT_EQ(p.size(), 1u);
    EXPECT_DOUBLE_EQ(p.eval({}), 6);

    p = compileText("(1 + 2) x");
    EXPECT_EQ(p.size(), 3u);  // const, var, mul
    EXPECT_TRUE(p.usesSlot(SymbolTable::X));
    EXPECT_FALSE(p.usesSlot(SymbolTable::Y));
}

TEST(GraphProgramEval, parameters) {
    SymbolTable symbols;
    size_t a = symbols.add("a");
    size_t b = symbols.add("b_1");
    auto p = compileText("a x^2 + b_1", symbols);
    EXPECT_TRUE(p.unresolvedNames().empty());
    std::vector<double> vars(symbols.size());
    vars[SymbolTable::X] = 3;
    vars[a] = 2;
    vars[b] = 1;
    EXPECT_DOUBLE_EQ(p.eval(vars), 19);
    vars[a] = -1;
    EXPECT_DOUBLE_EQ(p.eval(vars), -8);

    // Unknown names evaluate to NaN and are reported
    auto q = compileText("c x");
    EXPECT_EQ(q.unresolvedNames(), (std::vector<std::string>{"c"}));
    EXPECT_TRUE(std::isnan(q.eval(std::vector<double>{1, 1})));
}

TEST(GraphProgramEval, manyEvaluations) {
    // About the work of a few curves in one frame; this must be fast even in debug builds
    auto p = compileText("sin(x)^2 + 0.5x^3 - 4x + 3");
    std::vector<double> vars{0, 0};
    double sum = 0;
    for (int i = 0; i < 200000; i++) {
        vars[0] = -10 + 20.0 * i / 200000.0;
        sum += p.eval(vars);
    }
    EXPECT_TRUE(std::isfinite(sum));
}
