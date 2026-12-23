/*
 * Xournal++
 *
 * Syntax tree of a graph expression
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>       // for unique_ptr
#include <string>       // for string
#include <string_view>  // for string_view
#include <vector>       // for vector

#include "Builtins.h"  // for BuiltinFunction

namespace xoj::graph {

enum class NodeKind {
    Number,  ///< A literal or a built-in constant (pi, e)
    Var,     ///< x, y or a parameter
    Unary,   ///< -a, a!
    Binary,  ///< a + b, a - b, a * b, a / b, a ^ b
    Call,    ///< sin(a), max(a, b, ...); |a| is abs(a)
};

enum class UnaryOp { Neg, Factorial };

enum class BinaryOp { Add, Sub, Mul, Div, Pow };

struct Node {
    NodeKind kind = NodeKind::Number;
    double value = 0;                     ///< Number
    std::string name;                     ///< Var
    UnaryOp unaryOp = UnaryOp::Neg;       ///< Unary
    BinaryOp binaryOp = BinaryOp::Add;    ///< Binary
    const BuiltinFunction* fn = nullptr;  ///< Call
    std::vector<std::unique_ptr<Node>> children;

    static std::unique_ptr<Node> number(double v);
    static std::unique_ptr<Node> var(std::string name);
    static std::unique_ptr<Node> unary(UnaryOp op, std::unique_ptr<Node> a);
    static std::unique_ptr<Node> binary(BinaryOp op, std::unique_ptr<Node> a, std::unique_ptr<Node> b);
    static std::unique_ptr<Node> call(const BuiltinFunction* fn, std::vector<std::unique_ptr<Node>> args);

    std::unique_ptr<Node> clone() const;

    /// True if the expression contains no variables at all (also no parameters)
    bool isConstant() const;

    /// True if the node is exactly the variable `varName`
    bool isVar(std::string_view varName) const { return kind == NodeKind::Var && name == varName; }

    bool usesVar(std::string_view varName) const;

    /// Appends the names of all variables to `out` (each name once, in order of appearance)
    void collectVars(std::vector<std::string>& out) const;

    /// Evaluates a constant expression (variables are NaN)
    double evalConstant() const;

    /// Fully parenthesised form for tests and debugging, e.g. "(a*(x^2))"
    std::string toString() const;
};

}  // namespace xoj::graph
