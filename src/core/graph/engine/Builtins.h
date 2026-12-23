/*
 * Xournal++
 *
 * Built-in functions and constants of the graph engine
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>      // for size_t
#include <span>         // for span
#include <string_view>  // for string_view

namespace xoj::graph {

using Fn1 = double (*)(double);
using Fn2 = double (*)(double, double);

/**
 * A built-in function. The same table is used by the parser, the help text of the GUI and a future calculator.
 * Exactly one of fn1 / fn2 is set. A variadic function (min, max) has fn2 and is applied as a left fold.
 */
struct BuiltinFunction {
    std::string_view name;
    size_t minArgs;
    size_t maxArgs;  ///< VARIADIC for any number >= minArgs
    Fn1 fn1;
    Fn2 fn2;
    std::string_view signature;  ///< e.g. "atan2(y, x)", for the help text

    static constexpr size_t VARIADIC = static_cast<size_t>(-1);
};

struct BuiltinConstant {
    std::string_view name;
    double value;
};

/// All built-in functions (including aliases such as "arcsin")
std::span<const BuiltinFunction> builtinFunctions();

/// All built-in constants ("pi", "e", "tau")
std::span<const BuiltinConstant> builtinConstants();

/// nullptr if there is no such function
const BuiltinFunction* findFunction(std::string_view name);

/// nullptr if there is no such constant
const BuiltinConstant* findConstant(std::string_view name);

/// The inverse function used for sin^-1(x) etc., nullptr if there is none
const BuiltinFunction* inverseFunction(const BuiltinFunction* fn);

/// Gamma(x + 1) for real x, NaN where undefined
double factorial(double x);

}  // namespace xoj::graph
