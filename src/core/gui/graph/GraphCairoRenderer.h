/*
 * Xournal++
 *
 * Cairo drawing of graphs: the live canvas of the graph panel
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cairo.h>  // for cairo_t

namespace xoj::graph {
struct Geometry;
struct Viewport;
}  // namespace xoj::graph

namespace xoj::graph::gui {

struct CanvasStyle {
    bool grid = true;
    bool axes = true;
    double curveWidthPx = 2.5;
};

/// Draws background, grid, axes with tick labels and the curves of `geometry` (in plane coordinates) for `vp`
void drawCanvas(cairo_t* cr, const Viewport& vp, const Geometry& geometry, const CanvasStyle& style);

}  // namespace xoj::graph::gui
