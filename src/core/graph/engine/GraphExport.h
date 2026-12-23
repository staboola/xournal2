/*
 * Xournal++
 *
 * Geometry of a graph for insertion into a page
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>  // for size_t
#include <cstdint>  // for uint32_t
#include <string>   // for string
#include <vector>   // for vector

#include "GraphScene.h"  // for GraphScene
#include "Polyline.h"    // for Polyline, Vec2
#include "Viewport.h"    // for Viewport

namespace xoj::graph {

struct ExportOptions {
    double widthPt = 240;
    double heightPt = 180;
    bool grid = false;
    bool axes = true;
    bool labels = true;
    bool arrows = true;
    double curveWidth = 1.5;
    double axisWidth = 0.8;
    double gridWidth = 0.3;
    uint32_t axisRgb = 0x000000;
    uint32_t gridRgb = 0xc8c8c8;
    /// Approximate distance between ticks in points
    double tickSpacingPt = 40;
    /// Half length of a tick mark
    double tickLengthPt = 2;
    /// Length of an arrow head
    double arrowLengthPt = 4;
};

struct PageLine {
    enum class Role { Grid, Axis, Arrow, Tick, Curve };

    Polyline pts;
    uint32_t rgb = 0;
    double width = 1;
    bool dashed = false;
    Role role = Role::Curve;
    size_t item = 0;  ///< Curve: index of the item in the scene
};

struct PageLabel {
    /// Which point of the text box is at the anchor, e.g. TopCenter: the text is centred below the anchor
    enum class Align { TopLeft, TopCenter, TopRight, MiddleLeft, MiddleRight, BottomLeft, BottomCenter, BottomRight };

    std::string text;
    Vec2 anchor;
    Align align = Align::TopLeft;
};

/// A graph in page points: origin top left, y down, inside [0, width] x [0, height]
struct PageGraph {
    std::vector<PageLine> lines;  ///< Bottom to top: grid, axes, arrows, ticks, curves
    std::vector<PageLabel> labels;
    double width = 0;
    double height = 0;
};

/**
 * Maps the part `vp` of the plane to a box of widthPt x heightPt points. The curves are sampled again at the
 * resolution of the page (about 0.1 pt), clipped to the box and simplified (tolerance 0.05 pt).
 * Only the ranges of `vp` are used, not its size in pixels.
 */
PageGraph exportToPage(const GraphScene& scene, const Viewport& vp, const ExportOptions& options);

}  // namespace xoj::graph
