/*
 * Xournal++
 *
 * Error codes of the graph expression parser
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>      // for size_t
#include <string>       // for string
#include <string_view>  // for string_view

namespace xoj::graph {

/**
 * Error codes of the engine. The engine never produces translated text: the GUI maps these codes (plus the detail
 * string, e.g. a function name) to translated messages.
 */
enum class ParseErrorCode {
    UnexpectedCharacter,     ///< A character that is not part of the grammar, detail = the character
    UnexpectedToken,         ///< A token at a place where it makes no sense, detail = the token
    UnexpectedEnd,           ///< The input ends in the middle of an expression
    UnbalancedParen,         ///< Missing or extra ')' or ']'
    UnbalancedAbs,           ///< Missing closing '|'
    UnknownFunction,         ///< detail = the name, e.g. "arcsec"
    WrongArgCount,           ///< detail = the function name
    FunctionNeedsParens,     ///< A function with several arguments used without parentheses, detail = name
    EmptyInput,              ///< Nothing but white space
    TooManyEquals,           ///< More than one '='
    BadNumber,               ///< e.g. "1.2.3"
    ExpressionTooDeep,       ///< Nesting too deep (protection against stack overflow)
    InequalityNotSupported,  ///< '<', '>', '≤', '≥' (reserved for a later version)
    NothingToPlot,           ///< An equation without x or y that is not a parameter definition, e.g. "2 = 3"
    CircularDefinition,      ///< "a = b", "b = a", detail = the parameter name
    DuplicateDefinition,     ///< A parameter that is defined twice, detail = the parameter name
};

/// Stable, untranslated name of a code, e.g. "UnexpectedToken" (for logs and tests)
std::string_view toString(ParseErrorCode code);

struct ParseError {
    ParseErrorCode code;
    /// Byte range [begin, end) in the text as the user typed it
    size_t begin = 0;
    size_t end = 0;
    std::string detail;
};

}  // namespace xoj::graph
