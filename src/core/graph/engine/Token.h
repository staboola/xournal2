/*
 * Xournal++
 *
 * Tokens of the graph expression language
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>  // for size_t
#include <string>   // for string

namespace xoj::graph {

enum class TokenKind {
    Number,    ///< 12, 1.5, .5, 1e-3
    Ident,     ///< A run of letters with an optional subscript: "ax", "sin", "a_1" (split later by the parser)
    Plus,      ///< +
    Minus,     ///< -
    Star,      ///< *
    Slash,     ///< /
    Caret,     ///< ^ (also **)
    LParen,    ///< (
    RParen,    ///< )
    LBracket,  ///< [
    RBracket,  ///< ]
    Comma,     ///< ,
    Equals,    ///< =
    Bang,      ///< !
    Pipe,      ///< |
    End,       ///< End of input
};

struct Token {
    TokenKind kind;
    /// Byte range [begin, end) in the normalised text
    size_t begin;
    size_t end;
    /// The source text (identifier name for Ident)
    std::string text;
    /// The value for Number
    double number = 0;
};

}  // namespace xoj::graph
