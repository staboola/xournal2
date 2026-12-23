#include "Ast.h"

#include <algorithm>  // for find
#include <charconv>   // for to_chars
#include <cmath>      // for pow
#include <limits>     // for numeric_limits

namespace xoj::graph {

std::unique_ptr<Node> Node::number(double v) {
    auto n = std::make_unique<Node>();
    n->kind = NodeKind::Number;
    n->value = v;
    return n;
}

std::unique_ptr<Node> Node::var(std::string name) {
    auto n = std::make_unique<Node>();
    n->kind = NodeKind::Var;
    n->name = std::move(name);
    return n;
}

std::unique_ptr<Node> Node::unary(UnaryOp op, std::unique_ptr<Node> a) {
    auto n = std::make_unique<Node>();
    n->kind = NodeKind::Unary;
    n->unaryOp = op;
    n->children.push_back(std::move(a));
    return n;
}

std::unique_ptr<Node> Node::binary(BinaryOp op, std::unique_ptr<Node> a, std::unique_ptr<Node> b) {
    auto n = std::make_unique<Node>();
    n->kind = NodeKind::Binary;
    n->binaryOp = op;
    n->children.push_back(std::move(a));
    n->children.push_back(std::move(b));
    return n;
}

std::unique_ptr<Node> Node::call(const BuiltinFunction* fn, std::vector<std::unique_ptr<Node>> args) {
    auto n = std::make_unique<Node>();
    n->kind = NodeKind::Call;
    n->fn = fn;
    n->children = std::move(args);
    return n;
}

std::unique_ptr<Node> Node::clone() const {
    auto n = std::make_unique<Node>();
    n->kind = kind;
    n->value = value;
    n->name = name;
    n->unaryOp = unaryOp;
    n->binaryOp = binaryOp;
    n->fn = fn;
    n->children.reserve(children.size());
    for (const auto& c: children) {
        n->children.push_back(c->clone());
    }
    return n;
}

bool Node::isConstant() const {
    if (kind == NodeKind::Var) {
        return false;
    }
    for (const auto& c: children) {
        if (!c->isConstant()) {
            return false;
        }
    }
    return true;
}

bool Node::usesVar(std::string_view varName) const {
    if (isVar(varName)) {
        return true;
    }
    for (const auto& c: children) {
        if (c->usesVar(varName)) {
            return true;
        }
    }
    return false;
}

void Node::collectVars(std::vector<std::string>& out) const {
    if (kind == NodeKind::Var && std::find(out.begin(), out.end(), name) == out.end()) {
        out.push_back(name);
    }
    for (const auto& c: children) {
        c->collectVars(out);
    }
}

double Node::evalConstant() const {
    switch (kind) {
        case NodeKind::Number:
            return value;
        case NodeKind::Var:
            return std::numeric_limits<double>::quiet_NaN();
        case NodeKind::Unary: {
            double a = children[0]->evalConstant();
            return unaryOp == UnaryOp::Neg ? -a : factorial(a);
        }
        case NodeKind::Binary: {
            double a = children[0]->evalConstant();
            double b = children[1]->evalConstant();
            switch (binaryOp) {
                case BinaryOp::Add:
                    return a + b;
                case BinaryOp::Sub:
                    return a - b;
                case BinaryOp::Mul:
                    return a * b;
                case BinaryOp::Div:
                    return a / b;
                case BinaryOp::Pow:
                    return std::pow(a, b);
            }
            break;
        }
        case NodeKind::Call: {
            if (fn->fn1) {
                return fn->fn1(children[0]->evalConstant());
            }
            double acc = children[0]->evalConstant();
            for (size_t i = 1; i < children.size(); i++) {
                acc = fn->fn2(acc, children[i]->evalConstant());
            }
            return acc;
        }
    }
    return std::numeric_limits<double>::quiet_NaN();
}

std::string Node::toString() const {
    switch (kind) {
        case NodeKind::Number: {
            char buf[64];
            auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), value);
            return ec == std::errc() ? std::string(buf, ptr) : std::string("?");
        }
        case NodeKind::Var:
            return name;
        case NodeKind::Unary:
            if (unaryOp == UnaryOp::Neg) {
                return "(-" + children[0]->toString() + ")";
            }
            return "(" + children[0]->toString() + "!)";
        case NodeKind::Binary: {
            static constexpr char OPS[] = {'+', '-', '*', '/', '^'};
            return "(" + children[0]->toString() + OPS[static_cast<int>(binaryOp)] + children[1]->toString() + ")";
        }
        case NodeKind::Call: {
            std::string s = std::string(fn->name) + "(";
            for (size_t i = 0; i < children.size(); i++) {
                if (i > 0) {
                    s += ",";
                }
                s += children[i]->toString();
            }
            return s + ")";
        }
    }
    return "?";
}

}  // namespace xoj::graph
