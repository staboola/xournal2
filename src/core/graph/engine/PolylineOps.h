/*
 * Xournal++
 *
 * Clipping, simplification and stitching of polylines
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstdint>  // for uint64_t
#include <span>     // for span
#include <vector>   // for vector

#include "Polyline.h"  // for Polyline, Vec2

namespace xoj::graph {

struct Rect {
    double xMin;
    double yMin;
    double xMax;
    double yMax;
};

/// Clips each segment to `r` (Liang-Barsky). A line that leaves and re-enters the rectangle is split into pieces.
/// Only pieces with at least 2 points are returned.
std::vector<Polyline> clipToRect(const Polyline& line, const Rect& r);

std::vector<Polyline> clipToRect(const std::vector<Polyline>& lines, const Rect& r);

/// Ramer-Douglas-Peucker simplification. Keeps the end points; closed lines stay closed.
Polyline simplifyRdp(const Polyline& line, double tolerance);

/// A segment whose end points carry keys: segments that share a key are joined there
struct KeyedSegment {
    uint64_t keyA;
    uint64_t keyB;
    Vec2 a;
    Vec2 b;
};

/**
 * Joins segments that share end point keys into as few polylines as possible. A closed curve comes back with its
 * first point repeated at the end.
 */
std::vector<Polyline> stitchSegments(std::span<const KeyedSegment> segments);

}  // namespace xoj::graph
