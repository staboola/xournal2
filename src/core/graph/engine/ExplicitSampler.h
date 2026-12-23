/*
 * Xournal++
 *
 * Adaptive sampling of y = f(x) and x = g(y)
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>  // for size_t
#include <span>     // for span
#include <vector>   // for vector

#include "Polyline.h"  // for Polyline
#include "Program.h"   // for Program
#include "Viewport.h"  // for Viewport

namespace xoj::graph {

/// Which variable is sampled: x for y = f(x), y for x = g(y)
enum class SampleAxis { X, Y };

struct SamplerOptions {
    /// Allowed deviation of a chord from the curve, in pixels
    double tolPx = 0.3;
    /// Maximum bisection depth below the initial samples (more for domain edges)
    int maxDepth = 14;
    /// Safety limit for pathological functions such as sin(1/x)
    size_t maxEvaluations = 100000;
};

/**
 * Samples f over [t0, t1] (the variable in `varSlot` of `vars` is overwritten) and returns polylines in plane
 * coordinates, clipped to the viewport.
 *
 * Starts with about one sample per 4 pixels and subdivides where the chord deviates from the curve, at domain edges
 * (sqrt(x) starts at 0) and where the curve leaves the visible band. A jump that does not shrink when the interval is
 * halved (tan, 1/x, floor) breaks the line instead of drawing a vertical connector. NaN and infinity break the line.
 */
std::vector<Polyline> sampleExplicit(const Program& f, size_t varSlot, std::span<double> vars, double t0, double t1,
                                     const Viewport& vp, SampleAxis axis = SampleAxis::X,
                                     const SamplerOptions& options = {});

}  // namespace xoj::graph
