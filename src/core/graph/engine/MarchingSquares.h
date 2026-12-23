/*
 * Xournal++
 *
 * Implicit curves F(x, y) = 0 via marching squares
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <span>    // for span
#include <vector>  // for vector

#include "Polyline.h"  // for Polyline
#include "Program.h"   // for Program
#include "Viewport.h"  // for Viewport

namespace xoj::graph {

struct ImplicitOptions {
    /// Size of a cell of the base grid in pixels
    int cellPx = 6;
    /// Cells near the curve are split into 2^refineLevels x 2^refineLevels cells
    int refineLevels = 2;
};

/**
 * Traces F = 0 in the viewport (plus one cell of margin) and returns one polyline per connected piece of the curve
 * (closed curves have their first point repeated at the end). `vars` must have the slots of x and y; they are
 * overwritten, the other slots (parameters) are used as they are.
 *
 * A base grid is evaluated once. Cells with a sign change or where |F| is small compared to the spread of the corner
 * values (thin loops, tangencies) are refined, and so are their neighbours if the curve leaves through a shared edge.
 * Saddles are resolved with the value at the centre of the cell. Crossings are located by bisection on the edge;
 * a sign change through a pole (1/x, tan) is recognised because |F| grows instead of shrinking and is dropped.
 */
std::vector<Polyline> traceImplicit(const Program& F, std::span<double> vars, const Viewport& vp,
                                    const ImplicitOptions& options = {});

}  // namespace xoj::graph
