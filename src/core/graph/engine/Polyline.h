/*
 * Xournal++
 *
 * Basic geometry types of the graph engine
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

namespace xoj::graph {

struct Vec2 {
    double x = 0;
    double y = 0;

    friend bool operator==(const Vec2&, const Vec2&) = default;
};

using Polyline = std::vector<Vec2>;

}  // namespace xoj::graph
