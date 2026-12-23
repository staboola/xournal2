#include "MarchingSquares.h"

#include <algorithm>      // for max, min
#include <cmath>          // for isfinite, ceil, abs
#include <cstdint>        // for uint64_t
#include <optional>       // for optional
#include <unordered_map>  // for unordered_map

#include "PolylineOps.h"  // for stitchSegments
#include "SymbolTable.h"  // for SymbolTable

namespace xoj::graph {

namespace {
/// Bisection steps after which a crossing is accepted if |F| has become small
constexpr int ROOT_MIN_ITERATIONS = 6;
/// Bisection steps after which a crossing whose |F| did not become small is treated as a pole
constexpr int ROOT_MAX_ITERATIONS = 40;
/// |F| at the bracket must fall below this fraction of the values at the ends of the edge
constexpr double ROOT_SHRINK = 0.1;
/// A grid offset (as a fraction of a cell) so that symmetric points (the origin) do not fall on vertices
constexpr double GRID_PHASE = 0.01234567;
/// Upper bound for the number of base cells
constexpr double MAX_BASE_CELLS = 250000;

class Tracer {
public:
    Tracer(const Program& F, std::span<double> vars, const Viewport& vp, const ImplicitOptions& options):
            F(F), vars(vars) {
        double cellPx = std::max(options.cellPx, 1);
        // Keep the base grid within bounds for huge canvases
        while ((vp.widthPx / cellPx + 2) * (vp.heightPx / cellPx + 2) > MAX_BASE_CELLS) {
            cellPx *= 1.5;
        }
        int levels = std::clamp(options.refineLevels, 0, 6);
        sub = 1 << levels;
        nx = static_cast<int>(std::ceil(vp.widthPx / cellPx)) + 2;
        ny = static_cast<int>(std::ceil(vp.heightPx / cellPx)) + 2;
        double cw = cellPx / vp.pxPerUnitX();
        double ch = cellPx / vp.pxPerUnitY();
        x0 = vp.xMin - cw + GRID_PHASE * cw;
        y0 = vp.yMin - ch + GRID_PHASE * ch;
        fx = cw / sub;
        fy = ch / sub;
    }

    std::vector<Polyline> run() {
        // Base grid
        base.resize(static_cast<size_t>((nx + 1) * (ny + 1)));
        for (int j = 0; j <= ny; j++) {
            for (int i = 0; i <= nx; i++) {
                base[baseIndex(i, j)] = eval(i * sub, j * sub);
            }
        }

        // Cells near the curve
        state.assign(static_cast<size_t>(nx * ny), 0);
        for (int j = 0; j < ny; j++) {
            for (int i = 0; i < nx; i++) {
                if (needsRefinement(i, j)) {
                    enqueue(i, j);
                }
            }
        }
        while (!queue.empty()) {
            auto [i, j] = queue.back();
            queue.pop_back();
            processCell(i, j);
        }

        auto lines = stitchSegments(segments);
        std::vector<Polyline> out;
        for (auto& l: lines) {
            Polyline clean;
            for (const auto& p: l) {
                if (clean.empty() || !(clean.back() == p)) {
                    clean.push_back(p);
                }
            }
            if (clean.size() >= 2) {
                out.push_back(std::move(clean));
            }
        }
        return out;
    }

private:
    size_t baseIndex(int i, int j) const { return static_cast<size_t>(j * (nx + 1) + i); }

    double X(int I) const { return x0 + I * fx; }
    double Y(int J) const { return y0 + J * fy; }

    double evalAt(double x, double y) {
        vars[SymbolTable::X] = x;
        vars[SymbolTable::Y] = y;
        return F.eval(vars);
    }

    double eval(int I, int J) { return evalAt(X(I), Y(J)); }

    bool needsRefinement(int i, int j) const {
        double v[4] = {base[baseIndex(i, j)], base[baseIndex(i + 1, j)], base[baseIndex(i + 1, j + 1)],
                       base[baseIndex(i, j + 1)]};
        int finite = 0;
        int positive = 0;
        double minAbs = std::numeric_limits<double>::infinity();
        double lo = minAbs;
        double hi = -minAbs;
        for (double f: v) {
            if (!std::isfinite(f)) {
                continue;
            }
            finite++;
            positive += f > 0;
            minAbs = std::min(minAbs, std::abs(f));
            lo = std::min(lo, f);
            hi = std::max(hi, f);
        }
        if (finite == 0) {
            return false;
        }
        if (positive != 0 && positive != finite) {
            return true;  // sign change
        }
        // Small |F| compared to the spread: a thin loop or a tangency may hide inside
        return minAbs < 0.5 * (hi - lo);
    }

    void enqueue(int i, int j) {
        if (i < 0 || j < 0 || i >= nx || j >= ny) {
            return;
        }
        auto& s = state[static_cast<size_t>(j * nx + i)];
        if (s == 0) {
            s = 1;
            queue.emplace_back(i, j);
        }
    }

    static uint64_t edgeKey(int I, int J, int dir) {
        return (static_cast<uint64_t>(I) << 32) | (static_cast<uint64_t>(J) << 1) | static_cast<uint64_t>(dir);
    }

    /// The crossing on the fine edge from (I, J) in direction dir (0: +x, 1: +y), nullopt for a pole
    std::optional<Vec2> crossing(int I, int J, int dir, double fp, double fq) {
        uint64_t key = edgeKey(I, J, dir);
        auto it = crossingCache.find(key);
        if (it != crossingCache.end()) {
            return it->second;
        }
        Vec2 p{X(I), Y(J)};
        Vec2 q = dir == 0 ? Vec2{X(I + 1), Y(J)} : Vec2{X(I), Y(J + 1)};
        auto at = [&](double t) { return Vec2{p.x + t * (q.x - p.x), p.y + t * (q.y - p.y)}; };

        // Bisection. Near a root |F| shrinks with the bracket; near a pole (a sign change through infinity, as in 1/x
        // or tan) it grows. If one end of the edge is very close to the pole, |F| only grows once the bracket is
        // smaller than that distance, hence the long maximum.
        std::optional<Vec2> result;
        double lo = 0;
        double hi = 1;
        double flo = fp;
        double fhi = fq;
        double limit = ROOT_SHRINK * std::max(std::abs(fp), std::abs(fq));
        for (int k = 0; k < ROOT_MAX_ITERATIONS; k++) {
            if (k >= ROOT_MIN_ITERATIONS && std::max(std::abs(flo), std::abs(fhi)) <= limit) {
                double t = flo != fhi ? lo + (hi - lo) * flo / (flo - fhi) : (lo + hi) / 2;
                result = at(t);
                break;
            }
            double mid = (lo + hi) / 2;
            Vec2 m = at(mid);
            double fm = evalAt(m.x, m.y);
            if (!std::isfinite(fm)) {
                break;
            }
            if ((fm > 0) == (flo > 0)) {
                lo = mid;
                flo = fm;
            } else {
                hi = mid;
                fhi = fm;
            }
        }
        crossingCache.emplace(key, result);
        return result;
    }

    void processCell(int i, int j) {
        int n = sub + 1;
        values.resize(static_cast<size_t>(n * n));
        int I0 = i * sub;
        int J0 = j * sub;
        for (int v = 0; v < n; v++) {
            for (int u = 0; u < n; u++) {
                bool isBase = (u == 0 || u == sub) && (v == 0 || v == sub);
                values[static_cast<size_t>(v * n + u)] =
                        isBase ? base[baseIndex(i + u / sub, j + v / sub)] : eval(I0 + u, J0 + v);
            }
        }
        auto val = [&](int u, int v) { return values[static_cast<size_t>(v * n + u)]; };

        for (int v = 0; v < sub; v++) {
            for (int u = 0; u < sub; u++) {
                processFineCell(I0 + u, J0 + v, val(u, v), val(u + 1, v), val(u + 1, v + 1), val(u, v + 1));
            }
        }

        // Follow the curve into neighbours that were not refined
        for (int k = 0; k < sub; k++) {
            if (signChange(val(k, 0), val(k + 1, 0))) {
                enqueue(i, j - 1);
            }
            if (signChange(val(k, sub), val(k + 1, sub))) {
                enqueue(i, j + 1);
            }
            if (signChange(val(0, k), val(0, k + 1))) {
                enqueue(i - 1, j);
            }
            if (signChange(val(sub, k), val(sub, k + 1))) {
                enqueue(i + 1, j);
            }
        }
    }

    static bool signChange(double a, double b) { return std::isfinite(a) && std::isfinite(b) && (a > 0) != (b > 0); }

    /// f00 at (I, J), f10 at (I+1, J), f11 at (I+1, J+1), f01 at (I, J+1)
    void processFineCell(int I, int J, double f00, double f10, double f11, double f01) {
        if (!std::isfinite(f00) || !std::isfinite(f10) || !std::isfinite(f11) || !std::isfinite(f01)) {
            return;
        }
        int c = (f00 > 0) | ((f10 > 0) << 1) | ((f11 > 0) << 2) | ((f01 > 0) << 3);
        if (c == 0 || c == 15) {
            return;
        }
        // Edges: 0 bottom (00-10), 1 right (10-11), 2 top (01-11), 3 left (00-01)
        struct EdgeInfo {
            int I, J, dir;
            double fa, fb;
        };
        const EdgeInfo edges[4] = {
                {I, J, 0, f00, f10}, {I + 1, J, 1, f10, f11}, {I, J + 1, 0, f01, f11}, {I, J, 1, f00, f01}};
        auto addSegment = [&](int e1, int e2) {
            const auto& a = edges[e1];
            const auto& b = edges[e2];
            auto pa = crossing(a.I, a.J, a.dir, a.fa, a.fb);
            auto pb = crossing(b.I, b.J, b.dir, b.fa, b.fb);
            if (pa && pb) {
                segments.push_back({edgeKey(a.I, a.J, a.dir), edgeKey(b.I, b.J, b.dir), *pa, *pb});
            }
        };

        if (c == 5 || c == 10) {
            // Saddle: decide with the centre value which corners are connected
            double centre = evalAt(X(I) + fx / 2, Y(J) + fy / 2);
            bool centrePositive = centre > 0;
            bool separateCorners1And3 = (c == 5) == centrePositive;
            if (separateCorners1And3) {
                addSegment(0, 1);  // around corner 10
                addSegment(2, 3);  // around corner 01
            } else {
                addSegment(0, 3);  // around corner 00
                addSegment(1, 2);  // around corner 11
            }
            return;
        }
        int found[2];
        int count = 0;
        for (int e = 0; e < 4; e++) {
            if ((edges[e].fa > 0) != (edges[e].fb > 0)) {
                found[count++] = e;
            }
        }
        if (count == 2) {
            addSegment(found[0], found[1]);
        }
    }

    const Program& F;
    std::span<double> vars;
    int sub = 1;
    int nx = 0;
    int ny = 0;
    double x0 = 0;
    double y0 = 0;
    double fx = 1;
    double fy = 1;

    std::vector<double> base;
    std::vector<char> state;
    std::vector<std::pair<int, int>> queue;
    std::vector<double> values;
    std::unordered_map<uint64_t, std::optional<Vec2>> crossingCache;
    std::vector<KeyedSegment> segments;
};
}  // namespace

std::vector<Polyline> traceImplicit(const Program& F, std::span<double> vars, const Viewport& vp,
                                    const ImplicitOptions& options) {
    if (!F.isValid() || !vp.isValid() || vars.size() < 2) {
        return {};
    }
    return Tracer(F, vars, vp, options).run();
}

}  // namespace xoj::graph
