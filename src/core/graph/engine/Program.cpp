#include "Program.h"

#include <cmath>    // for pow, abs, isfinite
#include <limits>   // for numeric_limits
#include <numeric>  // for gcd
#include <optional>

namespace xoj::graph {

namespace {
constexpr double NaN = std::numeric_limits<double>::quiet_NaN();

/// If `d` is an integer of moderate size, returns it as int
std::optional<int> asInt(double d) {
    if (std::isfinite(d) && d == std::floor(d) && std::abs(d) <= 1e6) {
        return static_cast<int>(d);
    }
    return std::nullopt;
}

double oddRoot(double a, int num, int den) {
    double r = std::pow(std::abs(a), static_cast<double>(num) / static_cast<double>(den));
    return (a < 0 && num % 2 != 0) ? -r : r;
}
}  // namespace

class Program::Compiler {
public:
    Compiler(Program& prog, const SymbolTable& symbols, bool fold): prog(prog), symbols(symbols), fold(fold) {}

    void emit(const Node& n) {
        if (fold && n.kind != NodeKind::Number && n.isConstant()) {
            // Constant folding: evaluate the subtree with the same rules as at run time
            Program sub;
            Compiler(sub, symbols, false).emitRoot(n);
            pushConst(sub.eval({}));
            return;
        }
        switch (n.kind) {
            case NodeKind::Number:
                pushConst(n.value);
                return;
            case NodeKind::Var:
                if (auto slot = symbols.find(n.name)) {
                    add({OpCode::Var, static_cast<uint32_t>(*slot)}, +1);
                } else {
                    prog.unresolved.push_back(n.name);
                    pushConst(NaN);
                }
                return;
            case NodeKind::Unary:
                emit(*n.children[0]);
                add({n.unaryOp == UnaryOp::Neg ? OpCode::Neg : OpCode::Factorial}, 0);
                return;
            case NodeKind::Binary:
                if (n.binaryOp == BinaryOp::Pow && emitSpecialPower(n)) {
                    return;
                }
                emit(*n.children[0]);
                emit(*n.children[1]);
                add({binaryCode(n.binaryOp)}, -1);
                return;
            case NodeKind::Call:
                emit(*n.children[0]);
                if (n.fn->fn1) {
                    add({OpCode::Call1, 0, n.fn->fn1}, 0);
                    return;
                }
                for (size_t i = 1; i < n.children.size(); i++) {
                    emit(*n.children[i]);
                    add({OpCode::Call2, 0, nullptr, n.fn->fn2}, -1);
                }
                return;
        }
    }

    void emitRoot(const Node& n) {
        emit(n);
        prog.valid = prog.stackSize <= MAX_STACK && depth == 1;
        if (!prog.valid) {
            prog.ops.clear();
        }
    }

private:
    static OpCode binaryCode(BinaryOp op) {
        switch (op) {
            case BinaryOp::Add:
                return OpCode::Add;
            case BinaryOp::Sub:
                return OpCode::Sub;
            case BinaryOp::Mul:
                return OpCode::Mul;
            case BinaryOp::Div:
                return OpCode::Div;
            case BinaryOp::Pow:
                return OpCode::Pow;
        }
        return OpCode::Pow;
    }

    /// x^2 and x^(p/q) with constant p, q and odd q
    bool emitSpecialPower(const Node& n) {
        const Node& exponent = *n.children[1];
        if (!exponent.isConstant()) {
            return false;
        }
        const Node* e = &exponent;
        int sign = 1;
        while (e->kind == NodeKind::Unary && e->unaryOp == UnaryOp::Neg) {
            sign = -sign;
            e = e->children[0].get();
        }
        if (e->kind == NodeKind::Binary && e->binaryOp == BinaryOp::Div) {
            auto p = asInt(e->children[0]->evalConstant());
            auto q = asInt(e->children[1]->evalConstant());
            if (p && q && *q != 0) {
                int num = sign * *p;
                int den = *q;
                if (den < 0) {
                    num = -num;
                    den = -den;
                }
                int g = std::gcd(num, den);
                if (g > 1) {
                    num /= g;
                    den /= g;
                }
                if (den % 2 == 1 && den != 1) {
                    emit(*n.children[0]);
                    Op op{OpCode::OddRoot};
                    op.num = num;
                    op.den = den;
                    add(op, 0);
                    return true;
                }
            }
        }
        if (exponent.evalConstant() == 2.0) {
            emit(*n.children[0]);
            add({OpCode::Square}, 0);
            return true;
        }
        return false;
    }

    void pushConst(double v) {
        prog.constants.push_back(v);
        add({OpCode::Const, static_cast<uint32_t>(prog.constants.size() - 1)}, +1);
    }

    void add(Op op, int stackChange) {
        prog.ops.push_back(op);
        depth += stackChange;
        if (depth > 0 && static_cast<size_t>(depth) > prog.stackSize) {
            prog.stackSize = static_cast<size_t>(depth);
        }
    }

    Program& prog;
    const SymbolTable& symbols;
    bool fold;
    int depth = 0;
};

Program Program::compile(const Node& expr, const SymbolTable& symbols) {
    Program prog;
    Compiler(prog, symbols, true).emitRoot(expr);
    return prog;
}

double Program::eval(std::span<const double> vars) const {
    if (!valid) {
        return NaN;
    }
    double stack[MAX_STACK];
    size_t sp = 0;
    for (const Op& op: ops) {
        switch (op.code) {
            case OpCode::Const:
                stack[sp++] = constants[op.index];
                break;
            case OpCode::Var:
                stack[sp++] = op.index < vars.size() ? vars[op.index] : NaN;
                break;
            case OpCode::Neg:
                stack[sp - 1] = -stack[sp - 1];
                break;
            case OpCode::Add:
                --sp;
                stack[sp - 1] += stack[sp];
                break;
            case OpCode::Sub:
                --sp;
                stack[sp - 1] -= stack[sp];
                break;
            case OpCode::Mul:
                --sp;
                stack[sp - 1] *= stack[sp];
                break;
            case OpCode::Div:
                --sp;
                stack[sp - 1] /= stack[sp];
                break;
            case OpCode::Pow:
                --sp;
                stack[sp - 1] = std::pow(stack[sp - 1], stack[sp]);
                break;
            case OpCode::Square:
                stack[sp - 1] *= stack[sp - 1];
                break;
            case OpCode::OddRoot:
                stack[sp - 1] = oddRoot(stack[sp - 1], op.num, op.den);
                break;
            case OpCode::Call1:
                stack[sp - 1] = op.fn1(stack[sp - 1]);
                break;
            case OpCode::Call2:
                --sp;
                stack[sp - 1] = op.fn2(stack[sp - 1], stack[sp]);
                break;
            case OpCode::Factorial:
                stack[sp - 1] = factorial(stack[sp - 1]);
                break;
        }
    }
    return sp == 1 ? stack[0] : NaN;
}

bool Program::usesSlot(size_t slot) const {
    for (const Op& op: ops) {
        if (op.code == OpCode::Var && op.index == slot) {
            return true;
        }
    }
    return false;
}

}  // namespace xoj::graph
