/*
 * Xournal++
 *
 * Recursive descent parser of the graph expression language
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>      // for size_t
#include <memory>       // for unique_ptr
#include <optional>     // for optional
#include <string>       // for string
#include <string_view>  // for string_view

#include "Ast.h"          // for Node
#include "ParseError.h"   // for ParseError
#include "SymbolTable.h"  // for SymbolTable

namespace xoj::graph {

/// Maximum nesting depth (protection against stack overflow on pasted junk)
constexpr int MAX_PARSE_DEPTH = 256;

/// Maximum number of tokens. Long chains like "x+x+..." or "x!!!..." build deep trees without deep parser
/// recursion, and every later tree walk (and the destructor) is recursive.
constexpr size_t MAX_TOKENS = 2000;

struct ParseResult {
    std::unique_ptr<Node> expr;  ///< nullptr on error
    std::optional<ParseError> error;
};

struct LineParseResult {
    std::unique_ptr<Node> lhs;  ///< nullptr on error
    std::unique_ptr<Node> rhs;  ///< nullptr if there is no '='
    /// "f" for "f(x) = ...". Then lhs is the variable y.
    std::string functionName;
    std::optional<ParseError> error;
};

/**
 * Grammar (precedence from low to high):
 *
 *     line    := expr ('=' expr)?
 *     expr    := term (('+' | '-') term)*
 *     term    := unary (('*' | '/') unary | power)*      implicit multiplication: 2x, a x^2, (x-1)(x+2)
 *     unary   := ('-' | '+') unary | power               -x^2 = -(x^2)
 *     power   := postfix ('^' unary)?                    right associative: 2^3^2 = 2^9
 *     postfix := primary '!'*
 *     primary := number | name | call | '(' expr ')' | '[' expr ']' | '|' expr '|'
 *     call    := FUNC ('^' unary)? ('(' args ')' | argument)
 *
 * A function without parentheses takes an implicit product that stops at '+', '-' and at the next function:
 * "sin 2x" = sin(2x), "sin x cos x" = sin(x) * cos(x). "sin^2 x" = sin(x)^2, "sin^-1 x" = asin(x).
 * "log_2 x" is the logarithm to base 2.
 *
 * Runs of letters are split as Desmos does: the longest built-in function, constant or known symbol wins, otherwise
 * single letters, so "ax^2" = a*x^2 while "pi" and "sin" stay whole. "a_1" is one name.
 *
 * Error spans are byte positions in `text` as given.
 */
ParseResult parse(std::string_view text, const SymbolTable& symbols);

/// Parses an input line, which may contain one '='. "f(x) = ..." is returned as "y = ..." with functionName "f".
LineParseResult parseLine(std::string_view text, const SymbolTable& symbols);

}  // namespace xoj::graph
