#include "Builtins.h"

#include <array>    // for array
#include <cmath>    // for sin, cos, ...
#include <limits>   // for numeric_limits
#include <utility>  // for pair

namespace xoj::graph {

namespace {
constexpr double NaN = std::numeric_limits<double>::quiet_NaN();

double sign(double x) { return x > 0 ? 1.0 : (x < 0 ? -1.0 : (x == 0 ? 0.0 : NaN)); }

/// Mathematical modulo with the sign of the divisor: mod(-1, 3) = 2
double mod(double a, double b) {
    if (b == 0) {
        return NaN;
    }
    return a - b * std::floor(a / b);
}

double nCr(double n, double r) {
    if (n != std::floor(n) || r != std::floor(r) || n < 0 || r < 0 || r > n || n > 1e6) {
        return NaN;
    }
    if (r > n - r) {
        r = n - r;
    }
    double result = 1;
    for (double i = 1; i <= r; i += 1) {
        result = result * (n - r + i) / i;
    }
    return std::round(result);
}

constexpr size_t V = BuiltinFunction::VARIADIC;

// clang-format off
const std::array<BuiltinFunction, 37> FUNCTIONS{{
        {"sin", 1, 1, [](double x) { return std::sin(x); }, nullptr, "sin(x)"},
        {"cos", 1, 1, [](double x) { return std::cos(x); }, nullptr, "cos(x)"},
        {"tan", 1, 1, [](double x) { return std::tan(x); }, nullptr, "tan(x)"},
        {"sec", 1, 1, [](double x) { return 1.0 / std::cos(x); }, nullptr, "sec(x)"},
        {"csc", 1, 1, [](double x) { return 1.0 / std::sin(x); }, nullptr, "csc(x)"},
        {"cot", 1, 1, [](double x) { return std::cos(x) / std::sin(x); }, nullptr, "cot(x)"},
        {"asin", 1, 1, [](double x) { return std::asin(x); }, nullptr, "asin(x)"},
        {"acos", 1, 1, [](double x) { return std::acos(x); }, nullptr, "acos(x)"},
        {"atan", 1, 1, [](double x) { return std::atan(x); }, nullptr, "atan(x)"},
        {"arcsin", 1, 1, [](double x) { return std::asin(x); }, nullptr, "arcsin(x)"},
        {"arccos", 1, 1, [](double x) { return std::acos(x); }, nullptr, "arccos(x)"},
        {"arctan", 1, 1, [](double x) { return std::atan(x); }, nullptr, "arctan(x)"},
        {"atan2", 2, 2, nullptr, [](double y, double x) { return std::atan2(y, x); }, "atan2(y, x)"},
        {"sinh", 1, 1, [](double x) { return std::sinh(x); }, nullptr, "sinh(x)"},
        {"cosh", 1, 1, [](double x) { return std::cosh(x); }, nullptr, "cosh(x)"},
        {"tanh", 1, 1, [](double x) { return std::tanh(x); }, nullptr, "tanh(x)"},
        {"asinh", 1, 1, [](double x) { return std::asinh(x); }, nullptr, "asinh(x)"},
        {"acosh", 1, 1, [](double x) { return std::acosh(x); }, nullptr, "acosh(x)"},
        {"atanh", 1, 1, [](double x) { return std::atanh(x); }, nullptr, "atanh(x)"},
        {"exp", 1, 1, [](double x) { return std::exp(x); }, nullptr, "exp(x)"},
        {"ln", 1, 1, [](double x) { return std::log(x); }, nullptr, "ln(x)"},
        {"log", 1, 1, [](double x) { return std::log10(x); }, nullptr, "log(x)"},
        {"log10", 1, 1, [](double x) { return std::log10(x); }, nullptr, "log10(x)"},
        {"log2", 1, 1, [](double x) { return std::log2(x); }, nullptr, "log2(x)"},
        {"sqrt", 1, 1, [](double x) { return std::sqrt(x); }, nullptr, "sqrt(x)"},
        {"cbrt", 1, 1, [](double x) { return std::cbrt(x); }, nullptr, "cbrt(x)"},
        {"abs", 1, 1, [](double x) { return std::abs(x); }, nullptr, "abs(x)"},
        {"floor", 1, 1, [](double x) { return std::floor(x); }, nullptr, "floor(x)"},
        {"ceil", 1, 1, [](double x) { return std::ceil(x); }, nullptr, "ceil(x)"},
        {"round", 1, 1, [](double x) { return std::round(x); }, nullptr, "round(x)"},
        {"sign", 1, 1, sign, nullptr, "sign(x)"},
        {"sgn", 1, 1, sign, nullptr, "sgn(x)"},
        {"min", 2, V, nullptr, [](double a, double b) { return std::fmin(a, b); }, "min(a, b, ...)"},
        {"max", 2, V, nullptr, [](double a, double b) { return std::fmax(a, b); }, "max(a, b, ...)"},
        {"mod", 2, 2, nullptr, mod, "mod(a, b)"},
        {"nCr", 2, 2, nullptr, nCr, "nCr(n, r)"},
        {"gamma", 1, 1, [](double x) { return std::tgamma(x); }, nullptr, "gamma(x)"},
}};
// clang-format on

const std::array<BuiltinConstant, 3> CONSTANTS{{
        {"pi", 3.14159265358979323846},
        {"e", 2.71828182845904523536},
        {"tau", 6.28318530717958647692},
}};

}  // namespace

double factorial(double x) {
    if (x < 0 && x == std::floor(x)) {
        return NaN;
    }
    double r = std::tgamma(x + 1);
    return std::isfinite(r) ? r : NaN;
}

std::span<const BuiltinFunction> builtinFunctions() { return FUNCTIONS; }

std::span<const BuiltinConstant> builtinConstants() { return CONSTANTS; }

const BuiltinFunction* findFunction(std::string_view name) {
    for (const auto& f: FUNCTIONS) {
        if (f.name == name) {
            return &f;
        }
    }
    return nullptr;
}

const BuiltinConstant* findConstant(std::string_view name) {
    for (const auto& c: CONSTANTS) {
        if (c.name == name) {
            return &c;
        }
    }
    return nullptr;
}

const BuiltinFunction* inverseFunction(const BuiltinFunction* fn) {
    if (fn == nullptr) {
        return nullptr;
    }
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> INVERSES{{
            {"sin", "asin"},
            {"cos", "acos"},
            {"tan", "atan"},
            {"sinh", "asinh"},
            {"cosh", "acosh"},
            {"tanh", "atanh"},
    }};
    for (const auto& [f, inv]: INVERSES) {
        if (fn->name == f) {
            return findFunction(inv);
        }
    }
    return nullptr;
}

}  // namespace xoj::graph
