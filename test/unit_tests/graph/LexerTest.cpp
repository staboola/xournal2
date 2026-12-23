#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "graph/engine/Lexer.h"
#include "graph/engine/Unicode.h"

using namespace xoj::graph;

namespace {
std::vector<TokenKind> kinds(const LexResult& r) {
    std::vector<TokenKind> k;
    for (const auto& t: r.tokens) {
        k.push_back(t.kind);
    }
    return k;
}
}  // namespace

TEST(GraphLexer, numbers) {
    auto r = lex("12 1.5 .5 1e-3 2E+2 3.");
    ASSERT_FALSE(r.error);
    ASSERT_EQ(r.tokens.size(), 7u);
    EXPECT_DOUBLE_EQ(r.tokens[0].number, 12);
    EXPECT_DOUBLE_EQ(r.tokens[1].number, 1.5);
    EXPECT_DOUBLE_EQ(r.tokens[2].number, 0.5);
    EXPECT_DOUBLE_EQ(r.tokens[3].number, 1e-3);
    EXPECT_DOUBLE_EQ(r.tokens[4].number, 200);
    EXPECT_DOUBLE_EQ(r.tokens[5].number, 3);
    EXPECT_EQ(r.tokens[6].kind, TokenKind::End);
}

TEST(GraphLexer, exponentNeedsDigits) {
    // "2e" is 2*e, "2ex" is 2*e*x, "2e-x" is 2*e - x
    auto r = lex("2e-x");
    ASSERT_FALSE(r.error);
    EXPECT_EQ(kinds(r),
              (std::vector{TokenKind::Number, TokenKind::Ident, TokenKind::Minus, TokenKind::Ident, TokenKind::End}));
    EXPECT_EQ(r.tokens[1].text, "e");
}

TEST(GraphLexer, badNumber) {
    auto r = lex("x + 1.2.3");
    ASSERT_TRUE(r.error);
    EXPECT_EQ(r.error->code, ParseErrorCode::BadNumber);
    EXPECT_EQ(r.error->begin, 4u);
    EXPECT_EQ(r.error->end, 9u);
}

TEST(GraphLexer, operators) {
    auto r = lex("+-*/^()[],=!|**");
    ASSERT_FALSE(r.error);
    EXPECT_EQ(kinds(r), (std::vector{TokenKind::Plus, TokenKind::Minus, TokenKind::Star, TokenKind::Slash,
                                     TokenKind::Caret, TokenKind::LParen, TokenKind::RParen, TokenKind::LBracket,
                                     TokenKind::RBracket, TokenKind::Comma, TokenKind::Equals, TokenKind::Bang,
                                     TokenKind::Pipe, TokenKind::Caret, TokenKind::End}));
}

TEST(GraphLexer, identifiers) {
    auto r = lex("ax2 a_1 v_max log2(x) atan2 log25");
    ASSERT_FALSE(r.error);
    std::vector<std::string> texts;
    for (const auto& t: r.tokens) {
        texts.push_back(t.text);
    }
    EXPECT_EQ(texts,
              (std::vector<std::string>{"ax", "2", "a_1", "v_max", "log2", "(", "x", ")", "atan2", "log", "25", ""}));
}

TEST(GraphLexer, unexpectedCharacter) {
    auto r = lex("x + \xE2\x82\xAC");  // euro sign
    ASSERT_TRUE(r.error);
    EXPECT_EQ(r.error->code, ParseErrorCode::UnexpectedCharacter);
    EXPECT_EQ(r.error->begin, 4u);
    EXPECT_EQ(r.error->end, 7u);

    r = lex("y < x");
    ASSERT_TRUE(r.error);
    EXPECT_EQ(r.error->code, ParseErrorCode::InequalityNotSupported);
}

TEST(GraphUnicode, normalize) {
    EXPECT_EQ(normalizeInput("y = \u22122x\u00B2 + \u03C0").text, "y = -2x^2 + pi");
    EXPECT_EQ(normalizeInput("3\u00D74\u00F72\u00B7a\u22C5b").text, "3*4/2*a*b");
    EXPECT_EQ(normalizeInput("\u221A(x)").text, "sqrt(x)");
    EXPECT_EQ(normalizeInput("x\u207B\u00B9\u00B2").text, "x^-12");
    EXPECT_EQ(normalizeInput("a\u00A0b").text, "a b");
    EXPECT_EQ(normalizeInput("x \u2264 2").text, "x <= 2");
    EXPECT_EQ(normalizeInput("plain").text, "plain");
}

TEST(GraphUnicode, originMap) {
    // "π" is 2 bytes and becomes "pi"; "²" is 2 bytes and becomes "^2"
    std::string input = "\u03C0x\u00B2";
    auto n = normalizeInput(input);
    ASSERT_EQ(n.text, "pix^2");
    auto r = n.toOriginal(0, 2);  // "pi"
    EXPECT_EQ(r.begin, 0u);
    EXPECT_EQ(r.end, 2u);
    r = n.toOriginal(2, 3);  // "x"
    EXPECT_EQ(r.begin, 2u);
    EXPECT_EQ(r.end, 3u);
    r = n.toOriginal(3, 5);  // "^2"
    EXPECT_EQ(r.begin, 3u);
    EXPECT_EQ(r.end, 5u);
    r = n.toOriginal(5, 5);  // end of input
    EXPECT_EQ(r.begin, input.size());
}
