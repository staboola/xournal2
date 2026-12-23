/*
 * Xournal++
 *
 * Bytecode of a graph expression and its evaluator
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>  // for size_t
#include <cstdint>  // for uint8_t, uint32_t
#include <span>     // for span
#include <string>   // for string
#include <vector>   // for vector

#include "Ast.h"          // for Node
#include "Builtins.h"     // for Fn1, Fn2
#include "SymbolTable.h"  // for SymbolTable

namespace xoj::graph {

/**
 * A compiled expression: flat bytecode for a stack machine with constant folding.
 * Evaluation does not allocate and is safe to call from several threads at once.
 *
 * NaN (and ±inf) mean "undefined here", e.g. sqrt(-1) or 1/0. Exponents that are constant fractions with an odd
 * denominator (x^(1/3), x^(2/3)) are real odd roots, so they are defined for negative x.
 */
class Program {
public:
    /// Maximum stack depth of a program (the parser limits the nesting depth, so this is never reached in practice)
    static constexpr size_t MAX_STACK = 512;

    Program() = default;

    /// Compiles `expr`. Variables are looked up in `symbols`; unknown names evaluate to NaN (see unresolvedNames).
    static Program compile(const Node& expr, const SymbolTable& symbols);

    /// Evaluates the program. `vars` is indexed by the slots of the SymbolTable used for compiling.
    double eval(std::span<const double> vars) const;

    /// True if the program reads the variable in `slot`
    bool usesSlot(size_t slot) const;

    /// True if the program was compiled successfully (a default constructed program evaluates to NaN)
    bool isValid() const { return valid; }

    /// Number of operations (for tests of the constant folding)
    size_t size() const { return ops.size(); }

    /// Names that were not in the symbol table
    const std::vector<std::string>& unresolvedNames() const { return unresolved; }

private:
    enum class OpCode : uint8_t {
        Const,      ///< push constants[index]
        Var,        ///< push vars[index]
        Neg,        ///< a -> -a
        Add,        ///< a b -> a+b
        Sub,        ///< a b -> a-b
        Mul,        ///< a b -> a*b
        Div,        ///< a b -> a/b
        Pow,        ///< a b -> pow(a, b)
        Square,     ///< a -> a*a
        OddRoot,    ///< a -> a^(num/den) with odd den, defined for a < 0
        Call1,      ///< a -> fn1(a)
        Call2,      ///< a b -> fn2(a, b)
        Factorial,  ///< a -> a!
    };

    struct Op {
        OpCode code;
        uint32_t index = 0;
        Fn1 fn1 = nullptr;
        Fn2 fn2 = nullptr;
        int num = 0;  ///< OddRoot
        int den = 1;  ///< OddRoot
    };

    class Compiler;

    std::vector<Op> ops;
    std::vector<double> constants;
    std::vector<std::string> unresolved;
    size_t stackSize = 0;
    bool valid = false;
};

}  // namespace xoj::graph
