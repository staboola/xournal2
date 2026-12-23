#include "ExplicitSampler.h"

#include <algorithm>  // for clamp, max
#include <cmath>      // for isfinite, abs

#include "PolylineOps.h"  // for clipToRect

namespace xoj::graph {

namespace {
/// Domain edges are bisected deeper than ordinary subdivisions
constexpr int MAX_EDGE_DEPTH = 40;
/// Relative size (to the sampled range) below which a domain edge is not bisected further
constexpr double EDGE_RESOLUTION = 1e-9;
/// Chords narrower than this (in pixels) are not subdivided for curvature
constexpr double MIN_WIDTH_PX = 0.05;
/// Changes of less than this (in pixels) are never treated as a jump
constexpr double JUMP_MIN_PX = 1.0;

class Sampler {
public:
    Sampler(const Program& f, size_t slot, std::span<double> vars, double t0, double t1, const Viewport& vp,
            SampleAxis axis, const SamplerOptions& options):
            f(f), slot(slot), vars(vars), t0(t0), t1(t1), axis(axis), options(options) {
        bool alongX = axis == SampleAxis::X;
        pxPerT = alongX ? vp.pxPerUnitX() : vp.pxPerUnitY();
        pxPerV = alongX ? vp.pxPerUnitY() : vp.pxPerUnitX();
        vMin = alongX ? vp.yMin : vp.xMin;
        vMax = alongX ? vp.yMax : vp.xMax;
        double vRange = vMax - vMin;
        clampLo = vMin - 3 * vRange;
        clampHi = vMax + 3 * vRange;
        samples = std::max(8, (alongX ? vp.widthPx : vp.heightPx) / 4);
    }

    std::vector<Polyline> run() {
        double range = t1 - t0;
        // A tiny phase offset, so that symmetric points like x = 0 for 1/x do not land exactly on a sample
        double phase = 1e-7 * range;
        double h = (range - 2 * phase) / samples;
        double a = t0 + phase;
        double fa = eval(a);
        emit(a, fa);
        for (int i = 1; i <= samples; i++) {
            double b = (i == samples) ? t1 - phase : t0 + phase + i * h;
            double fb = eval(b);
            segment(a, fa, b, fb, 0);
            a = b;
            fa = fb;
        }
        endLine();
        return std::move(lines);
    }

private:
    double eval(double t) {
        vars[slot] = t;
        ++evaluations;
        return f.eval(vars);
    }

    bool inBand(double v) const { return v >= vMin && v <= vMax; }

    /// Adds samples in (a, b]; the point at a was already emitted
    void segment(double a, double fa, double b, double fb, int depth) {
        double m = (a + b) / 2;
        double fm = eval(m);
        int finite = int(std::isfinite(fa)) + int(std::isfinite(fm)) + int(std::isfinite(fb));
        bool budgetLeft = evaluations < options.maxEvaluations;

        if (finite == 0) {
            endLine();
            return;
        }

        bool subdivide = false;
        double deviationPx = 0;
        if (finite < 3) {
            // Domain edge: bisect towards it for clean end points (sqrt(x), ln(x))
            subdivide = budgetLeft && depth < MAX_EDGE_DEPTH && (b - a) > EDGE_RESOLUTION * (t1 - t0);
        } else {
            deviationPx = std::abs(fm - (fa + fb) / 2) * pxPerV;
            bool allAbove = fa > vMax && fm > vMax && fb > vMax;
            bool allBelow = fa < vMin && fm < vMin && fb < vMin;
            if (budgetLeft && depth < options.maxDepth && !allAbove && !allBelow) {
                bool wide = (b - a) * pxPerT > MIN_WIDTH_PX;
                bool crossesBand = inBand(fa) != inBand(fb) || inBand(fa) != inBand(fm);
                subdivide = (deviationPx > options.tolPx && wide) || crossesBand;
            }
        }

        if (subdivide) {
            segment(a, fa, m, fm, depth + 1);
            segment(m, fm, b, fb, depth + 1);
            return;
        }

        if (finite == 3) {
            if (std::abs(fb - fa) * pxPerV > JUMP_MIN_PX && isJump(a, fa, b, fb)) {
                endLine();
                emit(b, fb);
                return;
            }
            if (deviationPx > options.tolPx) {
                emit(m, fm);
            }
            emit(b, fb);
        } else {
            emit(m, fm);
            emit(b, fb);
        }
    }

    /**
     * Discontinuity test: follows the half with the larger change a few times. For a continuous function the change
     * shrinks (to 1/256 for a smooth one, to about 1/6 even for x^(1/3) at 0), for a jump it stays.
     */
    bool isJump(double a, double fa, double b, double fb) {
        double total = std::abs(fb - fa);
        double lo = a;
        double flo = fa;
        double hi = b;
        double fhi = fb;
        for (int k = 0; k < 8; k++) {
            double mid = (lo + hi) / 2;
            double fmid = eval(mid);
            if (!std::isfinite(fmid)) {
                return true;
            }
            if (std::abs(fmid - flo) >= std::abs(fhi - fmid)) {
                hi = mid;
                fhi = fmid;
            } else {
                lo = mid;
                flo = fmid;
            }
        }
        return std::abs(fhi - flo) > 0.5 * total;
    }

    void emit(double t, double v) {
        if (!std::isfinite(v)) {
            endLine();
            return;
        }
        // Keep coordinates in a sane range (never 1e300) before clipping
        v = std::clamp(v, clampLo, clampHi);
        current.push_back(axis == SampleAxis::X ? Vec2{t, v} : Vec2{v, t});
    }

    void endLine() {
        if (current.size() >= 2) {
            lines.push_back(std::move(current));
        }
        current.clear();
    }

    const Program& f;
    size_t slot;
    std::span<double> vars;
    double t0;
    double t1;
    SampleAxis axis;
    const SamplerOptions& options;

    double pxPerT = 1;
    double pxPerV = 1;
    double vMin = 0;
    double vMax = 0;
    double clampLo = 0;
    double clampHi = 0;
    int samples = 8;
    size_t evaluations = 0;

    Polyline current;
    std::vector<Polyline> lines;
};
}  // namespace

std::vector<Polyline> sampleExplicit(const Program& f, size_t varSlot, std::span<double> vars, double t0, double t1,
                                     const Viewport& vp, SampleAxis axis, const SamplerOptions& options) {
    if (!f.isValid() || !vp.isValid() || varSlot >= vars.size() || !(t1 > t0)) {
        return {};
    }
    auto raw = Sampler(f, varSlot, vars, t0, t1, vp, axis, options).run();
    return clipToRect(raw, Rect{vp.xMin, vp.yMin, vp.xMax, vp.yMax});
}

}  // namespace xoj::graph
