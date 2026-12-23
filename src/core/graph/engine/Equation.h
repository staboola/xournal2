/*
 * Xournal++
 *
 * Classification of one input line of the graph pane
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <memory>       // for unique_ptr
#include <optional>     // for optional
#include <string>       // for string
#include <string_view>  // for string_view
#include <vector>       // for vector

#include "Ast.h"          // for Node
#include "ParseError.h"   // for ParseError
#include "SymbolTable.h"  // for SymbolTable

namespace xoj::graph {

/**
 * One parsed and classified input line. The rules, in order:
 *
 * 1. Without '=': y = expr, or the implicit curve expr = 0 if expr contains y.
 * 2. "y = f(x)" (rhs without y), also mirrored ("f(x) = y"), and "f(x) = ...": ExplicitY.
 * 3. "x = g(y)" (rhs without x), also mirrored: ExplicitX, e.g. x = 2.
 * 4. "a = expr" with a single name other than x, y and an expr without x, y: ParamDef (a slider if expr is constant).
 * 5. Otherwise, if x or y appears: the implicit curve lhs - rhs = 0.
 * 6. Otherwise: NothingToPlot.
 */
struct Equation {
    enum class Kind {
        Empty,      ///< Only white space
        ExplicitY,  ///< y = f(x): expr = f(x)
        ExplicitX,  ///< x = g(y): expr = g(y)
        Implicit,   ///< F(x, y) = 0: expr = F
        ParamDef,   ///< paramName = expr (expr without x, y)
        Invalid,    ///< See error
    };

    static Equation parse(std::string_view text, const SymbolTable& symbols);

    /// True for "a = 2": a parameter with a slider (as opposed to "b = 2a", which is derived)
    bool isSliderDefinition() const { return kind == Kind::ParamDef && expr && expr->isConstant(); }

    Kind kind = Kind::Empty;
    std::unique_ptr<Node> expr;
    std::string paramName;     ///< ParamDef: the defined name
    std::string functionName;  ///< "f" for "f(x) = ..."
    /// Names used by expr other than x and y, in order of appearance (parameters this line depends on)
    std::vector<std::string> freeNames;
    std::optional<ParseError> error;
};

}  // namespace xoj::graph
