/*
 * Xournal++
 *
 * Names of the variables of the graph engine and their slots
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <algorithm>    // for find
#include <cstddef>      // for size_t
#include <optional>     // for optional
#include <string>       // for string
#include <string_view>  // for string_view
#include <vector>       // for vector

namespace xoj::graph {

/**
 * Maps a variable name to its slot in the value array passed to Program::eval.
 * The slots of x and y are fixed, parameters come after.
 */
class SymbolTable {
public:
    static constexpr size_t X = 0;
    static constexpr size_t Y = 1;

    SymbolTable(): symbolNames{"x", "y"} {}

    /// Adds the name if it is not yet known; returns its slot
    size_t add(std::string_view name) {
        if (auto slot = find(name)) {
            return *slot;
        }
        symbolNames.emplace_back(name);
        return symbolNames.size() - 1;
    }

    std::optional<size_t> find(std::string_view name) const {
        auto it = std::find(symbolNames.begin(), symbolNames.end(), name);
        if (it == symbolNames.end()) {
            return std::nullopt;
        }
        return static_cast<size_t>(it - symbolNames.begin());
    }

    bool contains(std::string_view name) const { return find(name).has_value(); }

    size_t size() const { return symbolNames.size(); }

    const std::string& name(size_t slot) const { return symbolNames.at(slot); }

    const std::vector<std::string>& names() const { return symbolNames; }

private:
    std::vector<std::string> symbolNames;
};

}  // namespace xoj::graph
