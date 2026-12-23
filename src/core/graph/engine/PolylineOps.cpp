#include "PolylineOps.h"

#include <algorithm>      // for reverse
#include <cmath>          // for hypot
#include <optional>       // for optional
#include <unordered_map>  // for unordered_map
#include <utility>        // for pair

namespace xoj::graph {

namespace {
struct ClipResult {
    Vec2 a;
    Vec2 b;
    bool clippedStart;
    bool clippedEnd;
};

std::optional<ClipResult> clipSegment(Vec2 p, Vec2 q, const Rect& r) {
    double dx = q.x - p.x;
    double dy = q.y - p.y;
    double t0 = 0;
    double t1 = 1;
    const double pk[4] = {-dx, dx, -dy, dy};
    const double qk[4] = {p.x - r.xMin, r.xMax - p.x, p.y - r.yMin, r.yMax - p.y};
    for (int i = 0; i < 4; i++) {
        if (pk[i] == 0) {
            if (qk[i] < 0) {
                return std::nullopt;  // parallel and outside
            }
            continue;
        }
        double t = qk[i] / pk[i];
        if (pk[i] < 0) {
            if (t > t1) {
                return std::nullopt;
            }
            t0 = std::max(t0, t);
        } else {
            if (t < t0) {
                return std::nullopt;
            }
            t1 = std::min(t1, t);
        }
    }
    ClipResult res;
    res.clippedStart = t0 > 0;
    res.clippedEnd = t1 < 1;
    res.a = res.clippedStart ? Vec2{p.x + t0 * dx, p.y + t0 * dy} : p;
    res.b = res.clippedEnd ? Vec2{p.x + t1 * dx, p.y + t1 * dy} : q;
    return res;
}

double distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    double len2 = dx * dx + dy * dy;
    double t = len2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2 : 0;
    t = std::clamp(t, 0.0, 1.0);
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}
}  // namespace

std::vector<Polyline> clipToRect(const Polyline& line, const Rect& r) {
    std::vector<Polyline> pieces;
    Polyline current;
    auto flush = [&]() {
        if (current.size() >= 2) {
            pieces.push_back(std::move(current));
        }
        current.clear();
    };
    for (size_t i = 0; i + 1 < line.size(); i++) {
        auto c = clipSegment(line[i], line[i + 1], r);
        if (!c) {
            flush();
            continue;
        }
        if (current.empty() || c->clippedStart) {
            flush();
            current.push_back(c->a);
        }
        current.push_back(c->b);
        if (c->clippedEnd) {
            flush();
        }
    }
    flush();
    return pieces;
}

std::vector<Polyline> clipToRect(const std::vector<Polyline>& lines, const Rect& r) {
    std::vector<Polyline> out;
    for (const auto& l: lines) {
        auto pieces = clipToRect(l, r);
        for (auto& p: pieces) {
            out.push_back(std::move(p));
        }
    }
    return out;
}

Polyline simplifyRdp(const Polyline& line, double tolerance) {
    if (line.size() <= 2) {
        return line;
    }
    std::vector<bool> keep(line.size(), false);
    keep.front() = true;
    keep.back() = true;
    std::vector<std::pair<size_t, size_t>> stack;
    stack.emplace_back(0, line.size() - 1);
    while (!stack.empty()) {
        auto [first, last] = stack.back();
        stack.pop_back();
        double maxDist = -1;
        size_t index = first;
        for (size_t i = first + 1; i < last; i++) {
            double d = distanceToSegment(line[i], line[first], line[last]);
            if (d > maxDist) {
                maxDist = d;
                index = i;
            }
        }
        if (index != first && maxDist > tolerance) {
            keep[index] = true;
            stack.emplace_back(first, index);
            stack.emplace_back(index, last);
        }
    }
    Polyline out;
    for (size_t i = 0; i < line.size(); i++) {
        if (keep[i]) {
            out.push_back(line[i]);
        }
    }
    return out;
}

std::vector<Polyline> stitchSegments(std::span<const KeyedSegment> segments) {
    // key -> segment ends (2 * segment index + 0 for a, + 1 for b)
    std::unordered_map<uint64_t, std::vector<size_t>> ends;
    ends.reserve(segments.size() * 2);
    for (size_t i = 0; i < segments.size(); i++) {
        if (segments[i].keyA == segments[i].keyB) {
            continue;  // degenerate
        }
        ends[segments[i].keyA].push_back(2 * i);
        ends[segments[i].keyB].push_back(2 * i + 1);
    }

    std::vector<bool> used(segments.size(), false);
    // Finds an unused segment with an end at `key`; returns the key and point of its other end
    auto takeNext = [&](uint64_t key, uint64_t& nextKey, Vec2& nextPoint) {
        auto it = ends.find(key);
        if (it == ends.end()) {
            return false;
        }
        for (size_t end: it->second) {
            size_t s = end / 2;
            if (used[s]) {
                continue;
            }
            used[s] = true;
            const auto& seg = segments[s];
            bool atA = end % 2 == 0;
            nextKey = atA ? seg.keyB : seg.keyA;
            nextPoint = atA ? seg.b : seg.a;
            return true;
        }
        return false;
    };

    std::vector<Polyline> result;
    for (size_t i = 0; i < segments.size(); i++) {
        if (used[i] || segments[i].keyA == segments[i].keyB) {
            continue;
        }
        used[i] = true;
        const auto& seg = segments[i];

        Polyline forward{seg.a, seg.b};
        uint64_t key = seg.keyB;
        uint64_t nextKey = 0;
        Vec2 nextPoint;
        bool closed = false;
        while (takeNext(key, nextKey, nextPoint)) {
            forward.push_back(nextPoint);
            key = nextKey;
            if (key == seg.keyA) {
                closed = true;
                break;
            }
        }
        if (closed) {
            forward.back() = forward.front();
            result.push_back(std::move(forward));
            continue;
        }

        Polyline backward;
        key = seg.keyA;
        while (takeNext(key, nextKey, nextPoint)) {
            backward.push_back(nextPoint);
            key = nextKey;
        }
        std::reverse(backward.begin(), backward.end());
        backward.insert(backward.end(), forward.begin(), forward.end());
        result.push_back(std::move(backward));
    }
    return result;
}

}  // namespace xoj::graph
