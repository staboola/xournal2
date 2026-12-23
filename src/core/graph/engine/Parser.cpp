#include "Parser.h"

#include <algorithm>  // for max, min
#include <charconv>   // for from_chars
#include <utility>    // for move
#include <vector>     // for vector

#include "Builtins.h"  // for findFunction, findConstant
#include "Lexer.h"     // for lex
#include "Unicode.h"   // for normalizeInput

namespace xoj::graph {

namespace {

/// Tokens after splitting identifiers
enum class PKind {
    Number,
    Name,
    Func,
    Plus,
    Minus,
    Star,
    Slash,
    Caret,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Comma,
    Equals,
    Bang,
    Pipe,
    End,
};

struct PTok {
    PKind kind;
    size_t begin;
    size_t end;
    std::string text;
    double number = 0;                    ///< Number (also constants)
    const BuiltinFunction* fn = nullptr;  ///< Func
    std::string subscript;                ///< Func: "2" in log_2
};

PKind mapKind(TokenKind k) {
    switch (k) {
        case TokenKind::Number:
            return PKind::Number;
        case TokenKind::Ident:
            return PKind::Name;
        case TokenKind::Plus:
            return PKind::Plus;
        case TokenKind::Minus:
            return PKind::Minus;
        case TokenKind::Star:
            return PKind::Star;
        case TokenKind::Slash:
            return PKind::Slash;
        case TokenKind::Caret:
            return PKind::Caret;
        case TokenKind::LParen:
            return PKind::LParen;
        case TokenKind::RParen:
            return PKind::RParen;
        case TokenKind::LBracket:
            return PKind::LBracket;
        case TokenKind::RBracket:
            return PKind::RBracket;
        case TokenKind::Comma:
            return PKind::Comma;
        case TokenKind::Equals:
            return PKind::Equals;
        case TokenKind::Bang:
            return PKind::Bang;
        case TokenKind::Pipe:
            return PKind::Pipe;
        case TokenKind::End:
            return PKind::End;
    }
    return PKind::End;
}

struct Failure {
    ParseError error;
};

[[noreturn]] void fail(ParseErrorCode code, size_t begin, size_t end, std::string detail = {}) {
    throw Failure{ParseError{code, begin, end, std::move(detail)}};
}

/**
 * Splits an identifier token into names, constants and functions, see the comment in Parser.h.
 * `followedByParen` is true if '(' directly follows the identifier.
 */
void splitIdentifier(const Token& t, bool followedByParen, const SymbolTable& symbols, std::vector<PTok>& out) {
    const std::string& text = t.text;
    if (symbols.contains(text)) {
        out.push_back({PKind::Name, t.begin, t.end, text});
        return;
    }
    size_t underscore = text.find('_');
    std::string_view letters = std::string_view(text).substr(0, underscore);
    std::string subscript = underscore == std::string::npos ? std::string() : text.substr(underscore + 1);

    size_t firstPiece = out.size();
    size_t freeRun = 0;
    size_t maxFreeRun = 0;
    size_t p = 0;
    while (p < letters.size()) {
        // Longest match of a function, constant or symbol starting at p
        size_t bestLen = 0;
        PTok best{PKind::Name, t.begin + p, t.begin + p + 1, std::string(letters.substr(p, 1))};
        for (size_t len = letters.size() - p; len >= 1; --len) {
            std::string_view candidate = letters.substr(p, len);
            if (const auto* fn = findFunction(candidate)) {
                best = {PKind::Func, t.begin + p, t.begin + p + len, std::string(candidate), 0, fn};
                bestLen = len;
                break;
            }
            if (const auto* c = findConstant(candidate)) {
                best = {PKind::Number, t.begin + p, t.begin + p + len, std::string(candidate), c->value};
                bestLen = len;
                break;
            }
            if (symbols.contains(candidate)) {
                best = {PKind::Name, t.begin + p, t.begin + p + len, std::string(candidate)};
                bestLen = len;
                break;
            }
        }
        if (bestLen == 0) {
            bestLen = 1;
            freeRun++;
            maxFreeRun = std::max(maxFreeRun, freeRun);
        } else {
            freeRun = 0;
        }
        out.push_back(std::move(best));
        p += bestLen;
    }

    if (followedByParen && letters.size() >= 3 && maxFreeRun >= 3) {
        // "arcsec(x)", "foo(x)": almost certainly a mistyped function, not a product of single letters
        out.resize(firstPiece);
        fail(ParseErrorCode::UnknownFunction, t.begin, t.end, std::string(letters));
    }

    if (!subscript.empty()) {
        PTok& last = out.back();
        last.end = t.end;
        if (last.kind == PKind::Func) {
            if (last.fn->name != "log") {
                fail(ParseErrorCode::UnknownFunction, t.begin, t.end, text);
            }
            last.subscript = subscript;
        } else {
            // a_1, also e_1 (a subscripted constant is an ordinary name)
            last.kind = PKind::Name;
            last.text += "_" + subscript;
        }
    }
}

class Parser {
public:
    Parser(std::vector<PTok> tokens): toks(std::move(tokens)) {}

    std::unique_ptr<Node> parseExpr() {
        auto left = parseTerm();
        while (peek().kind == PKind::Plus || peek().kind == PKind::Minus) {
            BinaryOp op = next().kind == PKind::Plus ? BinaryOp::Add : BinaryOp::Sub;
            left = Node::binary(op, std::move(left), parseTerm());
        }
        return left;
    }

    const PTok& peek(size_t ahead = 0) const { return toks[std::min(pos + ahead, toks.size() - 1)]; }

    const PTok& next() {
        const PTok& t = toks[pos];
        if (pos + 1 < toks.size()) {
            ++pos;
        }
        return t;
    }

    void skip(size_t n) {
        for (size_t i = 0; i < n; i++) {
            next();
        }
    }

    [[noreturn]] void unexpected(const PTok& t) {
        switch (t.kind) {
            case PKind::End:
                fail(ParseErrorCode::UnexpectedEnd, t.begin, t.end);
            case PKind::RParen:
            case PKind::RBracket:
                fail(ParseErrorCode::UnbalancedParen, t.begin, t.end, t.text);
            default:
                fail(ParseErrorCode::UnexpectedToken, t.begin, t.end, t.text);
        }
    }

private:
    struct DepthGuard {
        DepthGuard(Parser& p, const PTok& t): parser(p) {
            if (++parser.depth > MAX_PARSE_DEPTH) {
                fail(ParseErrorCode::ExpressionTooDeep, t.begin, t.end);
            }
        }
        ~DepthGuard() { --parser.depth; }
        DepthGuard(const DepthGuard&) = delete;
        DepthGuard& operator=(const DepthGuard&) = delete;
        Parser& parser;
    };

    bool startsFactor(const PTok& t) const {
        switch (t.kind) {
            case PKind::Number:
            case PKind::Name:
            case PKind::Func:
            case PKind::LParen:
            case PKind::LBracket:
                return true;
            case PKind::Pipe:
                // Inside |...| a '|' closes the absolute value
                return absDepth == 0;
            default:
                return false;
        }
    }

    std::unique_ptr<Node> parseTerm() {
        auto left = parseUnary();
        while (true) {
            const PTok& t = peek();
            if (t.kind == PKind::Star || t.kind == PKind::Slash) {
                BinaryOp op = next().kind == PKind::Star ? BinaryOp::Mul : BinaryOp::Div;
                left = Node::binary(op, std::move(left), parseUnary());
            } else if (startsFactor(t)) {
                left = Node::binary(BinaryOp::Mul, std::move(left), parsePower());
            } else {
                return left;
            }
        }
    }

    std::unique_ptr<Node> parseUnary() {
        DepthGuard guard(*this, peek());
        if (peek().kind == PKind::Minus) {
            next();
            return Node::unary(UnaryOp::Neg, parseUnary());
        }
        if (peek().kind == PKind::Plus) {
            next();
            return parseUnary();
        }
        return parsePower();
    }

    std::unique_ptr<Node> parsePower() {
        auto base = parsePostfix();
        if (peek().kind == PKind::Caret) {
            next();
            return Node::binary(BinaryOp::Pow, std::move(base), parseUnary());
        }
        return base;
    }

    std::unique_ptr<Node> parsePostfix() {
        auto node = parsePrimary();
        while (peek().kind == PKind::Bang) {
            next();
            node = Node::unary(UnaryOp::Factorial, std::move(node));
        }
        return node;
    }

    std::unique_ptr<Node> parseGroup(PKind close) {
        const PTok& open = next();
        int savedAbs = absDepth;
        absDepth = 0;
        auto inner = parseExpr();
        absDepth = savedAbs;
        if (peek().kind != close) {
            if (peek().kind == PKind::End || peek().kind == PKind::RParen || peek().kind == PKind::RBracket) {
                fail(ParseErrorCode::UnbalancedParen, open.begin, peek().end, open.text);
            }
            unexpected(peek());
        }
        next();
        return inner;
    }

    std::unique_ptr<Node> parsePrimary() {
        DepthGuard guard(*this, peek());
        const PTok& t = peek();
        switch (t.kind) {
            case PKind::Number:
                next();
                return Node::number(t.number);
            case PKind::Name:
                next();
                return Node::var(t.text);
            case PKind::Func:
                return parseCall();
            case PKind::LParen:
                return parseGroup(PKind::RParen);
            case PKind::LBracket:
                return parseGroup(PKind::RBracket);
            case PKind::Pipe: {
                const PTok& open = next();
                absDepth++;
                auto inner = parseExpr();
                absDepth--;
                if (peek().kind != PKind::Pipe) {
                    fail(ParseErrorCode::UnbalancedAbs, open.begin, peek().end);
                }
                next();
                std::vector<std::unique_ptr<Node>> args;
                args.push_back(std::move(inner));
                return Node::call(findFunction("abs"), std::move(args));
            }
            default:
                unexpected(t);
        }
    }

    /// Argument of a function without parentheses: an implicit product that stops at the next function
    std::unique_ptr<Node> parseImplicitArgument() {
        DepthGuard guard(*this, peek());
        if (peek().kind == PKind::Minus) {
            next();
            return Node::unary(UnaryOp::Neg, parseImplicitArgument());
        }
        if (peek().kind == PKind::Plus) {
            next();
            return parseImplicitArgument();
        }
        if (!startsFactor(peek())) {
            unexpected(peek());
        }
        auto arg = parsePower();
        while (startsFactor(peek()) && peek().kind != PKind::Func) {
            arg = Node::binary(BinaryOp::Mul, std::move(arg), parsePower());
        }
        return arg;
    }

    std::unique_ptr<Node> parseCall() {
        const PTok& f = next();
        const BuiltinFunction* fn = f.fn;
        std::string subscript = f.subscript;
        size_t begin = f.begin;

        std::unique_ptr<Node> exponent;
        if (peek().kind == PKind::Caret) {
            next();
            exponent = parseUnary();
        }

        std::vector<std::unique_ptr<Node>> args;
        size_t end = 0;
        if (peek().kind == PKind::LParen) {
            const PTok& open = next();
            int savedAbs = absDepth;
            absDepth = 0;
            if (peek().kind != PKind::RParen) {
                args.push_back(parseExpr());
                while (peek().kind == PKind::Comma) {
                    next();
                    args.push_back(parseExpr());
                }
            }
            absDepth = savedAbs;
            if (peek().kind != PKind::RParen) {
                if (peek().kind == PKind::End) {
                    fail(ParseErrorCode::UnbalancedParen, open.begin, peek().end, open.text);
                }
                unexpected(peek());
            }
            end = next().end;
        } else {
            if (fn->minArgs > 1) {
                fail(ParseErrorCode::FunctionNeedsParens, f.begin, f.end, std::string(fn->name));
            }
            args.push_back(parseImplicitArgument());
            end = peek().begin;
        }

        if (args.size() < fn->minArgs || (fn->maxArgs != BuiltinFunction::VARIADIC && args.size() > fn->maxArgs)) {
            fail(ParseErrorCode::WrongArgCount, begin, end, std::string(fn->name));
        }

        std::unique_ptr<Node> result;
        if (!subscript.empty()) {
            // log_b(x) = ln(x) / ln(b)
            std::unique_ptr<Node> base;
            if (subscript.find_first_not_of("0123456789") == std::string::npos) {
                double b = 0;
                std::from_chars(subscript.data(), subscript.data() + subscript.size(), b);
                base = Node::number(b);
            } else {
                base = Node::var(subscript);
            }
            const BuiltinFunction* ln = findFunction("ln");
            std::vector<std::unique_ptr<Node>> baseArgs;
            baseArgs.push_back(std::move(base));
            result = Node::binary(BinaryOp::Div, Node::call(ln, std::move(args)), Node::call(ln, std::move(baseArgs)));
        } else if (exponent && exponent->kind == NodeKind::Unary && exponent->unaryOp == UnaryOp::Neg &&
                   exponent->children[0]->kind == NodeKind::Number && exponent->children[0]->value == 1 &&
                   inverseFunction(fn) != nullptr) {
            // sin^-1(x) = asin(x)
            return Node::call(inverseFunction(fn), std::move(args));
        } else {
            result = Node::call(fn, std::move(args));
        }
        if (exponent) {
            result = Node::binary(BinaryOp::Pow, std::move(result), std::move(exponent));
        }
        return result;
    }

    std::vector<PTok> toks;
    size_t pos = 0;
    int depth = 0;
    int absDepth = 0;
};

/// Lexes and splits identifiers. Throws Failure.
std::vector<PTok> tokenize(std::string_view normalized, const SymbolTable& symbols) {
    LexResult lexed = lex(normalized);
    if (lexed.error) {
        throw Failure{*lexed.error};
    }
    std::vector<PTok> out;
    out.reserve(lexed.tokens.size());
    for (size_t i = 0; i < lexed.tokens.size(); i++) {
        const Token& t = lexed.tokens[i];
        if (t.kind == TokenKind::Ident) {
            const Token& nextTok = lexed.tokens[i + 1];  // there is always an End token
            bool followedByParen = nextTok.kind == TokenKind::LParen && nextTok.begin == t.end;
            splitIdentifier(t, followedByParen, symbols, out);
        } else {
            out.push_back({mapKind(t.kind), t.begin, t.end, t.text, t.number});
        }
        if (out.size() > MAX_TOKENS) {
            fail(ParseErrorCode::ExpressionTooDeep, 0, normalized.size());
        }
    }
    return out;
}

ParseError toOriginal(ParseError e, const NormalizedInput& input) {
    auto r = input.toOriginal(e.begin, e.end);
    e.begin = r.begin;
    e.end = r.end;
    return e;
}

}  // namespace

ParseResult parse(std::string_view text, const SymbolTable& symbols) {
    NormalizedInput input = normalizeInput(text);
    ParseResult result;
    try {
        Parser parser(tokenize(input.text, symbols));
        if (parser.peek().kind == PKind::End) {
            fail(ParseErrorCode::EmptyInput, 0, input.text.size());
        }
        result.expr = parser.parseExpr();
        if (parser.peek().kind != PKind::End) {
            parser.unexpected(parser.peek());
        }
    } catch (const Failure& f) {
        result.expr.reset();
        result.error = toOriginal(f.error, input);
    }
    return result;
}

LineParseResult parseLine(std::string_view text, const SymbolTable& symbols) {
    NormalizedInput input = normalizeInput(text);
    LineParseResult result;
    try {
        Parser parser(tokenize(input.text, symbols));
        if (parser.peek().kind == PKind::End) {
            fail(ParseErrorCode::EmptyInput, 0, input.text.size());
        }

        // Function definition "f(x) = ..."
        const PTok& f = parser.peek(0);
        if (f.kind == PKind::Name && f.text != "x" && f.text != "y" && parser.peek(1).kind == PKind::LParen &&
            parser.peek(1).begin == f.end && parser.peek(2).kind == PKind::Name && parser.peek(2).text == "x" &&
            parser.peek(3).kind == PKind::RParen && parser.peek(4).kind == PKind::Equals) {
            result.functionName = f.text;
            parser.skip(5);
            result.lhs = Node::var("y");
            result.rhs = parser.parseExpr();
        } else {
            result.lhs = parser.parseExpr();
            if (parser.peek().kind == PKind::Equals) {
                parser.next();
                result.rhs = parser.parseExpr();
            }
        }
        if (parser.peek().kind == PKind::Equals) {
            fail(ParseErrorCode::TooManyEquals, parser.peek().begin, parser.peek().end);
        }
        if (parser.peek().kind != PKind::End) {
            parser.unexpected(parser.peek());
        }
    } catch (const Failure& f) {
        result.lhs.reset();
        result.rhs.reset();
        result.functionName.clear();
        result.error = toOriginal(f.error, input);
    }
    return result;
}

}  // namespace xoj::graph
