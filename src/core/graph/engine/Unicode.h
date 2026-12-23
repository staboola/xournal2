/*
 * Xournal++
 *
 * Normalisation of typed or pasted maths text (Unicode minus, ×, π, ², ...)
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
#include <vector>       // for vector

namespace xoj::graph {

/**
 * The ASCII form of an input line, with a map back to the original byte positions.
 * Typed or pasted Unicode is common (Zoom chat, word processors), e.g. "y = −2x² + π".
 */
struct NormalizedInput {
    std::string text;
    /// For every byte of `text`: the byte range [begin, end) of the original character it comes from
    struct Range {
        size_t begin;
        size_t end;
    };
    std::vector<Range> origin;
    /// Length of the original text in bytes
    size_t originalSize = 0;

    /// Converts the range [begin, end) of `text` into a byte range of the original text
    Range toOriginal(size_t begin, size_t end) const;
};

/**
 * Maps − – → '-', × · ⋅ ∗ → '*', ÷ → '/', π → "pi", √ → "sqrt", superscripts (², ³, ⁻¹, ...) → "^2", "^3", "^-1",
 * ≤ ≥ → "<=" ">=" (reserved, the lexer reports them), no-break and thin spaces → ' '.
 * Everything else is copied unchanged.
 */
NormalizedInput normalizeInput(std::string_view input);

}  // namespace xoj::graph
