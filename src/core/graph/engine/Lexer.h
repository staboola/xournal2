/*
 * Xournal++
 *
 * Lexer of the graph expression language
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>     // for optional
#include <string_view>  // for string_view
#include <vector>       // for vector

#include "ParseError.h"  // for ParseError
#include "Token.h"       // for Token

namespace xoj::graph {

struct LexResult {
    std::vector<Token> tokens;  ///< Always ends with an End token if there is no error
    std::optional<ParseError> error;
};

/**
 * Splits normalised input (see normalizeInput) into tokens. Error spans are positions in the normalised text.
 *
 * '.' is the only decimal separator, because ',' separates function arguments.
 * Identifiers are runs of ASCII letters with an optional subscript ("a_1", "v_max"). Digits do not belong to an
 * identifier ("x2" is x*2), except for built-in names such as "log2" and "atan2".
 */
LexResult lex(std::string_view normalized);

}  // namespace xoj::graph
