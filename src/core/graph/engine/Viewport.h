/*
 * Xournal++
 *
 * The visible part of the plane and its mapping to pixels
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include "Polyline.h"  // for Vec2

namespace xoj::graph {

/**
 * The rectangle [xMin, xMax] x [yMin, yMax] of the plane, shown in widthPx x heightPx pixels.
 * Screen coordinates have their origin top left and y pointing down.
 */
struct Viewport {
    double xMin = -10;
    double xMax = 10;
    double yMin = -10;
    double yMax = 10;
    int widthPx = 400;
    int heightPx = 400;

    /// x in [-10, 10], y centred on 0 with equal aspect
    static Viewport standard(int widthPx, int heightPx);

    double width() const { return xMax - xMin; }
    double height() const { return yMax - yMin; }
    double pxPerUnitX() const { return widthPx / width(); }
    double pxPerUnitY() const { return heightPx / height(); }

    double toScreenX(double x) const { return (x - xMin) * pxPerUnitX(); }
    double toScreenY(double y) const { return (yMax - y) * pxPerUnitY(); }
    double toMathX(double px) const { return xMin + px / pxPerUnitX(); }
    double toMathY(double py) const { return yMax - py / pxPerUnitY(); }
    Vec2 toScreen(Vec2 p) const { return {toScreenX(p.x), toScreenY(p.y)}; }
    Vec2 toMath(Vec2 px) const { return {toMathX(px.x), toMathY(px.y)}; }

    /// Zooms about the pixel (px, py), which stays where it is. factor > 1 zooms in.
    void zoomAt(double px, double py, double factor);

    /// Moves the content by (dx, dy) pixels, as when dragging it
    void panPx(double dx, double dy);

    /// Makes one unit the same number of pixels on both axes. Keeps the centre and the x range.
    void setEqualAspect();

    /// True if one unit has (almost) the same number of pixels on both axes
    bool hasEqualAspect() const;

    /// Changes the size in pixels, keeping the centre and the scale (a bigger canvas shows more of the plane)
    void resize(int newWidthPx, int newHeightPx);

    /// Finite, non-empty ranges and a positive size
    bool isValid() const;

    /// Smallest and largest allowed width / height of the ranges
    static constexpr double MIN_RANGE = 1e-9;
    static constexpr double MAX_RANGE = 1e9;
};

}  // namespace xoj::graph
