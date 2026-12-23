#include "Lexer.h"

#include <charconv>      // for from_chars
#include <string>        // for string
#include <system_error>  // for errc

#include "Builtins.h"  // for builtinFunctions

namespace xoj::graph {

namespace {
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/// Length of the UTF-8 sequence at s[i] (at least 1)
size_t sequenceLength(std::string_view s, size_t i) {
    size_t n = 1;
    while (i + n < s.size() && (static_cast<unsigned char>(s[i + n]) & 0xC0) == 0x80) {
        ++n;
    }
    return n;
}

/**
 * If the letters `letters` followed by the digits at s[pos] end in a built-in name with digits ("log2", "atan2",
 * "log10"), returns the number of digits that belong to the identifier, otherwise 0.
 */
size_t builtinDigitSuffix(std::string_view letters, std::string_view s, size_t pos) {
    size_t digitsEnd = pos;
    while (digitsEnd < s.size() && isDigit(s[digitsEnd])) {
        ++digitsEnd;
    }
    std::string_view digits = s.substr(pos, digitsEnd - pos);
    for (const auto& f: builtinFunctions()) {
        size_t firstDigit = f.name.find_first_of("0123456789");
        if (firstDigit == std::string_view::npos) {
            continue;
        }
        std::string_view fLetters = f.name.substr(0, firstDigit);
        std::string_view fDigits = f.name.substr(firstDigit);
        if (letters.ends_with(fLetters) && digits == fDigits) {
            return fDigits.size();
        }
    }
    return 0;
}
}  // namespace

LexResult lex(std::string_view s) {
    LexResult result;
    auto& tokens = result.tokens;
    auto error = [&](ParseErrorCode code, size_t begin, size_t end) {
        result.error = ParseError{code, begin, end, std::string(s.substr(begin, end - begin))};
        tokens.clear();
        return result;
    };

    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        if (isSpace(c)) {
            ++i;
            continue;
        }
        size_t begin = i;

        if (isDigit(c) || (c == '.' && i + 1 < s.size() && isDigit(s[i + 1]))) {
            while (i < s.size() && isDigit(s[i])) {
                ++i;
            }
            if (i < s.size() && s[i] == '.') {
                ++i;
                while (i < s.size() && isDigit(s[i])) {
                    ++i;
                }
            }
            // Exponent, only if digits follow: "2e" and "2ex" are 2*e and 2*e*x
            if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
                size_t j = i + 1;
                if (j < s.size() && (s[j] == '+' || s[j] == '-')) {
                    ++j;
                }
                if (j < s.size() && isDigit(s[j])) {
                    i = j;
                    while (i < s.size() && isDigit(s[i])) {
                        ++i;
                    }
                }
            }
            if (i < s.size() && s[i] == '.') {
                // "1.2.3" or "1e3.5"
                size_t end = i + 1;
                while (end < s.size() && (isDigit(s[end]) || s[end] == '.')) {
                    ++end;
                }
                return error(ParseErrorCode::BadNumber, begin, end);
            }
            double value = 0;
            auto [ptr, ec] = std::from_chars(s.data() + begin, s.data() + i, value);
            if (ec != std::errc() || ptr != s.data() + i) {
                return error(ParseErrorCode::BadNumber, begin, i);
            }
            tokens.push_back({TokenKind::Number, begin, i, std::string(s.substr(begin, i - begin)), value});
            continue;
        }

        if (isLetter(c)) {
            while (i < s.size() && isLetter(s[i])) {
                ++i;
            }
            if (i < s.size() && isDigit(s[i])) {
                i += builtinDigitSuffix(s.substr(begin, i - begin), s, i);
            }
            // Subscript: a_1, v_max
            if (i + 1 < s.size() && s[i] == '_' && (isLetter(s[i + 1]) || isDigit(s[i + 1]))) {
                ++i;
                while (i < s.size() && (isLetter(s[i]) || isDigit(s[i]))) {
                    ++i;
                }
            }
            tokens.push_back({TokenKind::Ident, begin, i, std::string(s.substr(begin, i - begin))});
            continue;
        }

        TokenKind kind{};
        size_t len = 1;
        switch (c) {
            case '+':
                kind = TokenKind::Plus;
                break;
            case '-':
                kind = TokenKind::Minus;
                break;
            case '*':
                if (i + 1 < s.size() && s[i + 1] == '*') {
                    kind = TokenKind::Caret;  // Python style power
                    len = 2;
                } else {
                    kind = TokenKind::Star;
                }
                break;
            case '/':
                kind = TokenKind::Slash;
                break;
            case '^':
                kind = TokenKind::Caret;
                break;
            case '(':
                kind = TokenKind::LParen;
                break;
            case ')':
                kind = TokenKind::RParen;
                break;
            case '[':
                kind = TokenKind::LBracket;
                break;
            case ']':
                kind = TokenKind::RBracket;
                break;
            case ',':
                kind = TokenKind::Comma;
                break;
            case '=':
                kind = TokenKind::Equals;
                break;
            case '!':
                kind = TokenKind::Bang;
                break;
            case '|':
                kind = TokenKind::Pipe;
                break;
            case '<':
            case '>': {
                size_t end = i + 1;
                if (end < s.size() && s[end] == '=') {
                    ++end;
                }
                return error(ParseErrorCode::InequalityNotSupported, begin, end);
            }
            default:
                return error(ParseErrorCode::UnexpectedCharacter, begin, begin + sequenceLength(s, begin));
        }
        i += len;
        tokens.push_back({kind, begin, i, std::string(s.substr(begin, len))});
    }
    tokens.push_back({TokenKind::End, s.size(), s.size(), ""});
    return result;
}

}  // namespace xoj::graph
