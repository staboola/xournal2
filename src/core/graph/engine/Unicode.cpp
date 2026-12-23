#include "Unicode.h"

#include <algorithm>  // for min
#include <array>      // for array

namespace xoj::graph {

namespace {
struct Replacement {
    std::string_view utf8;
    std::string_view ascii;
    bool superscript;  ///< Superscripts get a '^' in front, unless they follow another superscript
};

// clang-format off
constexpr std::array<Replacement, 33> REPLACEMENTS{{
        {"\u2212", "-", false},  // − minus sign
        {"\u2013", "-", false},  // – en dash (word processors)
        {"\u2012", "-", false},  // ‒ figure dash
        {"\u00D7", "*", false},  // × multiplication sign
        {"\u00B7", "*", false},  // · middle dot
        {"\u22C5", "*", false},  // ⋅ dot operator
        {"\u2217", "*", false},  // ∗ asterisk operator
        {"\u2219", "*", false},  // ∙ bullet operator
        {"\u00F7", "/", false},  // ÷ division sign
        {"\u2215", "/", false},  // ∕ division slash
        {"\u03C0", "pi", false},  // π
        {"\u221A", "sqrt", false},  // √
        {"\u2264", "<=", false},  // ≤
        {"\u2265", ">=", false},  // ≥
        {"\u00A0", " ", false},  // no-break space
        {"\u2009", " ", false},  // thin space
        {"\u202F", " ", false},  // narrow no-break space
        {"\u200B", "", false},  // zero width space
        {"\u2070", "0", true},  // ⁰
        {"\u00B9", "1", true},  // ¹
        {"\u00B2", "2", true},  // ²
        {"\u00B3", "3", true},  // ³
        {"\u2074", "4", true},  // ⁴
        {"\u2075", "5", true},  // ⁵
        {"\u2076", "6", true},  // ⁶
        {"\u2077", "7", true},  // ⁷
        {"\u2078", "8", true},  // ⁸
        {"\u2079", "9", true},  // ⁹
        {"\u207B", "-", true},  // ⁻
        {"\u207A", "+", true},  // ⁺
        {"\uFF08", "(", false},  // （ fullwidth parentheses (CJK input methods)
        {"\uFF09", ")", false},  // ）
        {"\uFF1D", "=", false},  // ＝
}};
// clang-format on

/// Length in bytes of the UTF-8 sequence starting with `c` (1 for invalid bytes)
size_t utf8Length(unsigned char c) {
    if (c < 0x80) {
        return 1;
    }
    if ((c & 0xE0) == 0xC0) {
        return 2;
    }
    if ((c & 0xF0) == 0xE0) {
        return 3;
    }
    if ((c & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}
}  // namespace

auto NormalizedInput::toOriginal(size_t begin, size_t end) const -> Range {
    if (origin.empty() || begin >= origin.size()) {
        return {originalSize, originalSize};
    }
    Range r{origin[begin].begin, origin[begin].end};
    if (end > begin) {
        r.end = origin[std::min(end, origin.size()) - 1].end;
    }
    return r;
}

NormalizedInput normalizeInput(std::string_view input) {
    NormalizedInput out;
    out.originalSize = input.size();
    out.text.reserve(input.size());
    out.origin.reserve(input.size());

    auto append = [&out](std::string_view s, size_t begin, size_t end) {
        for (char c: s) {
            out.text.push_back(c);
            out.origin.push_back({begin, end});
        }
    };

    bool lastWasSuperscript = false;
    size_t i = 0;
    while (i < input.size()) {
        auto c = static_cast<unsigned char>(input[i]);
        if (c < 0x80) {
            append(input.substr(i, 1), i, i + 1);
            lastWasSuperscript = false;
            ++i;
            continue;
        }
        size_t len = std::min(utf8Length(c), input.size() - i);
        std::string_view seq = input.substr(i, len);
        const Replacement* found = nullptr;
        for (const auto& r: REPLACEMENTS) {
            if (r.utf8 == seq) {
                found = &r;
                break;
            }
        }
        if (found == nullptr) {
            append(seq, i, i + len);
            lastWasSuperscript = false;
        } else {
            if (found->superscript && !lastWasSuperscript) {
                append("^", i, i + len);
            }
            append(found->ascii, i, i + len);
            lastWasSuperscript = found->superscript;
        }
        i += len;
    }
    return out;
}

}  // namespace xoj::graph
