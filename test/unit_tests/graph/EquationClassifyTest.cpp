#include <string>

#include <gtest/gtest.h>

#include "graph/engine/Equation.h"

using namespace xoj::graph;
using Kind = Equation::Kind;

namespace {
Equation eq(std::string_view text) { return Equation::parse(text, SymbolTable()); }

std::string exprOf(std::string_view text) {
    auto e = eq(text);
    return e.expr ? e.expr->toString() : "null";
}
}  // namespace

TEST(GraphEquationClassify, explicitY) {
    EXPECT_EQ(eq("y = x^2 - 4x + 3").kind, Kind::ExplicitY);
    EXPECT_EQ(exprOf("y = x^2"), "(x^2)");
    EXPECT_EQ(eq("x^2").kind, Kind::ExplicitY);
    EXPECT_EQ(eq("2x + 1 = y").kind, Kind::ExplicitY);
    EXPECT_EQ(exprOf("2x + 1 = y"), "((2*x)+1)");
    EXPECT_EQ(eq("y = 2").kind, Kind::ExplicitY);
    EXPECT_EQ(eq("3").kind, Kind::ExplicitY);
    EXPECT_EQ(eq("x = y").kind, Kind::ExplicitY);

    auto f = eq("f(x) = sin x");
    EXPECT_EQ(f.kind, Kind::ExplicitY);
    EXPECT_EQ(f.functionName, "f");
    EXPECT_EQ(f.expr->toString(), "sin(x)");
}

TEST(GraphEquationClassify, explicitX) {
    EXPECT_EQ(eq("x = 2").kind, Kind::ExplicitX);
    EXPECT_EQ(eq("x = y^2").kind, Kind::ExplicitX);
    EXPECT_EQ(exprOf("x = y^2"), "(y^2)");
    EXPECT_EQ(eq("y^2 - 1 = x").kind, Kind::ExplicitX);
}

TEST(GraphEquationClassify, implicit) {
    auto c = eq("x^2 + y^2 = 4");
    EXPECT_EQ(c.kind, Kind::Implicit);
    EXPECT_EQ(c.expr->toString(), "(((x^2)+(y^2))-4)");
    EXPECT_EQ(eq("x^2 + y^2 - 4").kind, Kind::Implicit);
    EXPECT_EQ(eq("xy = 1").kind, Kind::Implicit);
    EXPECT_EQ(eq("y^2 = x^3 - x").kind, Kind::Implicit);
    EXPECT_EQ(eq("2y = 3x").kind, Kind::Implicit);
    EXPECT_EQ(eq("2y = x").kind, Kind::ExplicitX);
    EXPECT_EQ(eq("y = y").kind, Kind::Implicit);
    EXPECT_EQ(eq("x^2 = 4").kind, Kind::Implicit);
}

TEST(GraphEquationClassify, parameters) {
    auto a = eq("a = 2");
    EXPECT_EQ(a.kind, Kind::ParamDef);
    EXPECT_EQ(a.paramName, "a");
    EXPECT_TRUE(a.isSliderDefinition());
    EXPECT_TRUE(a.freeNames.empty());

    auto b = eq("b_1 = 2a + 1");
    EXPECT_EQ(b.kind, Kind::ParamDef);
    EXPECT_EQ(b.paramName, "b_1");
    EXPECT_FALSE(b.isSliderDefinition());
    EXPECT_EQ(b.freeNames, (std::vector<std::string>{"a"}));

    auto c = eq("c = c + 1");
    EXPECT_EQ(c.kind, Kind::Invalid);
    EXPECT_EQ(c.error->code, ParseErrorCode::CircularDefinition);
}

TEST(GraphEquationClassify, freeNames) {
    auto e = eq("y = a x^2 + b x + c");
    EXPECT_EQ(e.kind, Kind::ExplicitY);
    EXPECT_EQ(e.freeNames, (std::vector<std::string>{"a", "b", "c"}));
    EXPECT_TRUE(eq("y = x^2 + pi").freeNames.empty());
}

TEST(GraphEquationClassify, invalid) {
    EXPECT_EQ(eq("").kind, Kind::Empty);
    EXPECT_EQ(eq("  ").kind, Kind::Empty);
    EXPECT_FALSE(eq("").error);

    auto n = eq("2 = 3");
    EXPECT_EQ(n.kind, Kind::Invalid);
    EXPECT_EQ(n.error->code, ParseErrorCode::NothingToPlot);

    auto t = eq("y = x = 2");
    EXPECT_EQ(t.kind, Kind::Invalid);
    EXPECT_EQ(t.error->code, ParseErrorCode::TooManyEquals);

    EXPECT_EQ(eq("y = (x").error->code, ParseErrorCode::UnbalancedParen);
    EXPECT_EQ(eq("y < x").error->code, ParseErrorCode::InequalityNotSupported);
}
