#include <string>

#include <gtest/gtest.h>

#include "graph/engine/Parser.h"

using namespace xoj::graph;

namespace {
std::string p(std::string_view text, const SymbolTable& symbols = SymbolTable()) {
    auto r = parse(text, symbols);
    if (r.error) {
        return "error:" + std::string(toString(r.error->code));
    }
    return r.expr->toString();
}

ParseError err(std::string_view text) {
    auto r = parse(text, SymbolTable());
    EXPECT_TRUE(r.error.has_value()) << text;
    return r.error.value_or(ParseError{});
}
}  // namespace

TEST(GraphParser, precedence) {
    EXPECT_EQ(p("1+2*3"), "(1+(2*3))");
    EXPECT_EQ(p("1-2-3"), "((1-2)-3)");
    EXPECT_EQ(p("8/4/2"), "((8/4)/2)");
    EXPECT_EQ(p("-x^2"), "(-(x^2))");
    EXPECT_EQ(p("2^3^2"), "(2^(3^2))");
    EXPECT_EQ(p("2^-x"), "(2^(-x))");
    EXPECT_EQ(p("e^-x^2"), "(2.718281828459045^(-(x^2)))");
    EXPECT_EQ(p("3!"), "(3!)");
    EXPECT_EQ(p("x**2"), "(x^2)");
    EXPECT_EQ(p("+x"), "x");
}

TEST(GraphParser, implicitMultiplication) {
    EXPECT_EQ(p("2x"), "(2*x)");
    EXPECT_EQ(p("a x^2"), "(a*(x^2))");
    EXPECT_EQ(p("ax^2"), "(a*(x^2))");
    EXPECT_EQ(p("2(x+1)"), "(2*(x+1))");
    EXPECT_EQ(p("(x-1)(x+2)"), "((x-1)*(x+2))");
    EXPECT_EQ(p("3sin(x)"), "(3*sin(x))");
    EXPECT_EQ(p("2pi"), "(2*3.141592653589793)");
    EXPECT_EQ(p("2|x|"), "(2*abs(x))");
    EXPECT_EQ(p("x2"), "(x*2)");
    EXPECT_EQ(p("2x^2-4x+3"), "(((2*(x^2))-(4*x))+3)");
}

TEST(GraphParser, identifierSplitting) {
    EXPECT_EQ(p("pi"), "3.141592653589793");
    EXPECT_EQ(p("sinx"), "sin(x)");
    EXPECT_EQ(p("xy"), "(x*y)");
    EXPECT_EQ(p("a_1 x"), "(a_1*x)");
    EXPECT_EQ(p("ka_1"), "(k*a_1)");
    EXPECT_EQ(p("sinhx"), "sinh(x)");
    EXPECT_EQ(p("exp(x)"), "exp(x)");

    SymbolTable symbols;
    symbols.add("ab");
    EXPECT_EQ(p("abx", symbols), "(ab*x)");
}

TEST(GraphParser, functionsWithoutParentheses) {
    EXPECT_EQ(p("sin x"), "sin(x)");
    EXPECT_EQ(p("sin 2x"), "sin((2*x))");
    EXPECT_EQ(p("sin x + 1"), "(sin(x)+1)");
    EXPECT_EQ(p("sin x cos x"), "(sin(x)*cos(x))");
    EXPECT_EQ(p("2 sin x cos x"), "((2*sin(x))*cos(x))");
    EXPECT_EQ(p("sin x^2"), "sin((x^2))");
    EXPECT_EQ(p("sin -x"), "sin((-x))");
    EXPECT_EQ(p("sqrt x"), "sqrt(x)");
}

TEST(GraphParser, functionPowers) {
    EXPECT_EQ(p("sin^2 x"), "(sin(x)^2)");
    EXPECT_EQ(p("sin^2(x)"), "(sin(x)^2)");
    EXPECT_EQ(p("sin(x)^2"), "(sin(x)^2)");
    EXPECT_EQ(p("sin^-1(x)"), "asin(x)");
    EXPECT_EQ(p("log_2 x"), "(ln(x)/ln(2))");
    EXPECT_EQ(p("log2(x)"), "log2(x)");
    EXPECT_EQ(p("atan2(y, x)"), "atan2(y,x)");
    EXPECT_EQ(p("max(1, x, 3)"), "max(1,x,3)");
}

TEST(GraphParser, groupingAndAbs) {
    EXPECT_EQ(p("[x+1]^2"), "((x+1)^2)");
    EXPECT_EQ(p("|x - 1|"), "abs((x-1))");
    EXPECT_EQ(p("|x| + |y|"), "(abs(x)+abs(y))");
    EXPECT_EQ(p("|(|x|-1)|"), "abs((abs(x)-1))");
}

TEST(GraphParser, unicode) {
    EXPECT_EQ(p("\u22122x\u00B2"), "((-2)*(x^2))");
    EXPECT_EQ(p("2\u03C0x"), "((2*3.141592653589793)*x)");
    EXPECT_EQ(p("\u221Ax"), "sqrt(x)");
}

TEST(GraphParser, errors) {
    EXPECT_EQ(err("").code, ParseErrorCode::EmptyInput);
    EXPECT_EQ(err("   ").code, ParseErrorCode::EmptyInput);
    EXPECT_EQ(err("x +").code, ParseErrorCode::UnexpectedEnd);
    EXPECT_EQ(err("x + * 2").code, ParseErrorCode::UnexpectedToken);

    auto e = err("(x + 1");
    EXPECT_EQ(e.code, ParseErrorCode::UnbalancedParen);
    EXPECT_EQ(e.begin, 0u);
    EXPECT_EQ(err("x + 1)").code, ParseErrorCode::UnbalancedParen);
    EXPECT_EQ(err("|x").code, ParseErrorCode::UnbalancedAbs);
    EXPECT_EQ(err("sin()").code, ParseErrorCode::WrongArgCount);
    EXPECT_EQ(err("sin(x, 2)").code, ParseErrorCode::WrongArgCount);
    EXPECT_EQ(err("atan2 x").code, ParseErrorCode::FunctionNeedsParens);
    EXPECT_EQ(err("x = 2").code, ParseErrorCode::UnexpectedToken);

    e = err("arcsec(x)");
    EXPECT_EQ(e.code, ParseErrorCode::UnknownFunction);
    EXPECT_EQ(e.detail, "arcsec");
    EXPECT_EQ(e.begin, 0u);
    EXPECT_EQ(e.end, 6u);

    // Spans point into the original (non-normalised) text: "π" is 2 bytes, "pi" after normalisation
    e = err("\u03C0 + 1.2.3");
    EXPECT_EQ(e.code, ParseErrorCode::BadNumber);
    EXPECT_EQ(e.begin, 5u);
    EXPECT_EQ(e.end, 10u);
}

TEST(GraphParser, depthLimit) {
    std::string deep(1000, '(');
    deep += "x";
    deep += std::string(1000, ')');
    EXPECT_EQ(err(deep).code, ParseErrorCode::ExpressionTooDeep);

    std::string negs(1000, '-');
    negs += "x";
    EXPECT_EQ(err(negs).code, ParseErrorCode::ExpressionTooDeep);

    // Long flat chains build deep trees too: they must be rejected, not overflow the stack later
    std::string sum = "x";
    std::string bangs = "x";
    for (int i = 0; i < 100000; i++) {
        sum += "+x";
        bangs += "!";
    }
    EXPECT_EQ(err(sum).code, ParseErrorCode::ExpressionTooDeep);
    EXPECT_EQ(err(bangs).code, ParseErrorCode::ExpressionTooDeep);

    std::string ok = std::string(50, '(') + "x" + std::string(50, ')');
    EXPECT_EQ(p(ok), "x");
}

TEST(GraphParser, lines) {
    auto r = parseLine("y = x^2", SymbolTable());
    ASSERT_FALSE(r.error);
    EXPECT_EQ(r.lhs->toString(), "y");
    EXPECT_EQ(r.rhs->toString(), "(x^2)");

    r = parseLine("x^2 + y^2", SymbolTable());
    ASSERT_FALSE(r.error);
    EXPECT_EQ(r.rhs, nullptr);

    r = parseLine("f(x) = 2x + 1", SymbolTable());
    ASSERT_FALSE(r.error);
    EXPECT_EQ(r.functionName, "f");
    EXPECT_EQ(r.lhs->toString(), "y");
    EXPECT_EQ(r.rhs->toString(), "((2*x)+1)");

    r = parseLine("y = x = 2", SymbolTable());
    ASSERT_TRUE(r.error);
    EXPECT_EQ(r.error->code, ParseErrorCode::TooManyEquals);
    EXPECT_EQ(r.error->begin, 6u);

    r = parseLine("y = ", SymbolTable());
    ASSERT_TRUE(r.error);
    EXPECT_EQ(r.error->code, ParseErrorCode::UnexpectedEnd);
}

TEST(GraphParser, astHelpers) {
    auto r = parse("a x^2 + sin(b)", SymbolTable());
    ASSERT_TRUE(r.expr);
    std::vector<std::string> vars;
    r.expr->collectVars(vars);
    EXPECT_EQ(vars, (std::vector<std::string>{"a", "x", "b"}));
    EXPECT_FALSE(r.expr->isConstant());
    EXPECT_TRUE(r.expr->usesVar("b"));
    EXPECT_FALSE(r.expr->usesVar("y"));
    EXPECT_EQ(r.expr->clone()->toString(), r.expr->toString());

    auto c = parse("2^10 - 3!", SymbolTable());
    ASSERT_TRUE(c.expr);
    EXPECT_TRUE(c.expr->isConstant());
    EXPECT_DOUBLE_EQ(c.expr->evalConstant(), 1018);
}
