/*
 * Xournal++
 *
 * Positions and labels of axis ticks
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string
#include <vector>  // for vector

namespace xoj::graph {

/// A step of 1, 2 or 5 times a power of ten, so that `range` holds about `targetCount` steps
double niceStep(double range, int targetCount);

/// The multiples of niceStep(max - min, targetCount) in [min, max]. Exactly 0 where the axis is.
std::vector<double> niceTicks(double min, double max, int targetCount);

/// The minor step for a major step from niceStep: 1 -> 0.2, 2 -> 0.5, 5 -> 1 (times the power of ten)
double minorStep(double majorStep);

/**
 * Label of a tick at `value` on an axis with ticks every `step`: as many decimals as the step needs, trailing zeros
 * removed, never "-0" or "0.30000000000000004". Very large or small values use the form "2e6", "2.5e-7".
 * The decimal separator is always '.', whatever the locale.
 */
std::string formatTick(double value, double step);

/// A value as the user would type it: at most 12 significant digits, so 2.3000000000000003 is "2.3". Locale-free.
std::string formatNumber(double value);

}  // namespace xoj::graph
