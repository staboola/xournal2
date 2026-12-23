/*
 * Xournal++
 *
 * Cairo drawing of graphs: the live canvas of the graph panel and the image export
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
struct PageGraph;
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

/// Draws a graph exported for the page (in points, origin top left) without background. Labels use `fontName`.
void drawPageGraph(cairo_t* cr, const PageGraph& graph, const char* fontName, double fontSizePt);

}  // namespace xoj::graph::gui
