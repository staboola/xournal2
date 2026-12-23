#include "Equation.h"

#include <algorithm>  // for remove_if
#include <utility>    // for move

#include "Parser.h"  // for parseLine

namespace xoj::graph {

namespace {
bool isXY(const std::string& name) { return name == "x" || name == "y"; }

bool usesXY(const Node& n) { return n.usesVar("x") || n.usesVar("y"); }
}  // namespace

Equation Equation::parse(std::string_view text, const SymbolTable& symbols) {
    Equation eq;
    LineParseResult line = parseLine(text, symbols);
    if (line.error) {
        if (line.error->code == ParseErrorCode::EmptyInput) {
            eq.kind = Kind::Empty;
        } else {
            eq.kind = Kind::Invalid;
            eq.error = std::move(line.error);
        }
        return eq;
    }
    eq.functionName = std::move(line.functionName);

    auto& lhs = line.lhs;
    auto& rhs = line.rhs;
    if (!rhs) {
        // Rule 1
        eq.kind = lhs->usesVar("y") ? Kind::Implicit : Kind::ExplicitY;
        eq.expr = std::move(lhs);
    } else if (lhs->isVar("y") && !rhs->usesVar("y")) {
        // Rule 2
        eq.kind = Kind::ExplicitY;
        eq.expr = std::move(rhs);
    } else if (rhs->isVar("y") && !lhs->usesVar("y")) {
        eq.kind = Kind::ExplicitY;
        eq.expr = std::move(lhs);
    } else if (lhs->isVar("x") && !rhs->usesVar("x")) {
        // Rule 3
        eq.kind = Kind::ExplicitX;
        eq.expr = std::move(rhs);
    } else if (rhs->isVar("x") && !lhs->usesVar("x")) {
        eq.kind = Kind::ExplicitX;
        eq.expr = std::move(lhs);
    } else if (lhs->kind == NodeKind::Var && !isXY(lhs->name) && !usesXY(*rhs)) {
        // Rule 4
        if (rhs->usesVar(lhs->name)) {
            eq.kind = Kind::Invalid;
            eq.error = ParseError{ParseErrorCode::CircularDefinition, 0, text.size(), lhs->name};
            return eq;
        }
        eq.kind = Kind::ParamDef;
        eq.paramName = lhs->name;
        eq.expr = std::move(rhs);
    } else if (usesXY(*lhs) || usesXY(*rhs)) {
        // Rule 5
        eq.kind = Kind::Implicit;
        eq.expr = Node::binary(BinaryOp::Sub, std::move(lhs), std::move(rhs));
    } else {
        eq.kind = Kind::Invalid;
        eq.error = ParseError{ParseErrorCode::NothingToPlot, 0, text.size(), {}};
        return eq;
    }

    eq.expr->collectVars(eq.freeNames);
    eq.freeNames.erase(std::remove_if(eq.freeNames.begin(), eq.freeNames.end(), isXY), eq.freeNames.end());
    return eq;
}

}  // namespace xoj::graph
