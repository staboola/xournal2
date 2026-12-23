#include "GraphExport.h"

#include <algorithm>  // for max, clamp
#include <cmath>      // for lround, abs

#include "AxisTicks.h"    // for niceStep, niceTicks, formatTick
#include "PolylineOps.h"  // for clipToRect, simplifyRdp

namespace xoj::graph {

namespace {
/// RDP tolerance for exported curves, in points
constexpr double SIMPLIFY_TOLERANCE_PT = 0.05;
/// Gap between a tick mark and its label
constexpr double LABEL_GAP_PT = 1.5;
/// Ticks (and labels) closer than this to the end of an axis are left out, so they do not collide with arrows
constexpr double END_MARGIN_PT = 6;
}  // namespace

PageGraph exportToPage(const GraphScene& scene, const Viewport& vp, const ExportOptions& opt) {
    PageGraph pg;
    pg.width = opt.widthPt;
    pg.height = opt.heightPt;
    if (!(opt.widthPt > 0) || !(opt.heightPt > 0) || !(vp.xMax > vp.xMin) || !(vp.yMax > vp.yMin)) {
        return pg;
    }
    const double W = opt.widthPt;
    const double H = opt.heightPt;

    // One pixel of this viewport is one point on the page
    Viewport ev = vp;
    ev.widthPx = std::max(1, static_cast<int>(std::lround(W)));
    ev.heightPx = std::max(1, static_cast<int>(std::lround(H)));
    auto toPage = [&](Vec2 p) { return Vec2{(p.x - vp.xMin) / vp.width() * W, (vp.yMax - p.y) / vp.height() * H}; };
    auto pageX = [&](double x) { return toPage({x, 0}).x; };
    auto pageY = [&](double y) { return toPage({0, y}).y; };

    auto addLine = [&](Polyline pts, PageLine::Role role, uint32_t rgb, double width) {
        PageLine l;
        l.pts = std::move(pts);
        l.role = role;
        l.rgb = rgb;
        l.width = width;
        pg.lines.push_back(std::move(l));
    };

    int targetX = std::max(2, static_cast<int>(W / opt.tickSpacingPt));
    int targetY = std::max(2, static_cast<int>(H / opt.tickSpacingPt));
    double stepX = niceStep(vp.width(), targetX);
    double stepY = niceStep(vp.height(), targetY);
    if (vp.hasEqualAspect()) {
        // Same step on both axes, so the grid has squares
        stepX = stepY = std::max(stepX, stepY);
    }
    auto ticksX = niceTicks(vp.xMin, vp.xMax, std::max(1, static_cast<int>(std::lround(vp.width() / stepX))));
    auto ticksY = niceTicks(vp.yMin, vp.yMax, std::max(1, static_cast<int>(std::lround(vp.height() / stepY))));

    bool xAxisVisible = opt.axes && vp.yMin < 0 && vp.yMax > 0;
    bool yAxisVisible = opt.axes && vp.xMin < 0 && vp.xMax > 0;
    double axisY = pageY(0);  // where the x-axis is
    double axisX = pageX(0);  // where the y-axis is

    if (opt.grid) {
        for (double t: ticksX) {
            if (yAxisVisible && t == 0) {
                continue;
            }
            double px = pageX(t);
            addLine({{px, 0}, {px, H}}, PageLine::Role::Grid, opt.gridRgb, opt.gridWidth);
        }
        for (double t: ticksY) {
            if (xAxisVisible && t == 0) {
                continue;
            }
            double py = pageY(t);
            addLine({{0, py}, {W, py}}, PageLine::Role::Grid, opt.gridRgb, opt.gridWidth);
        }
    }

    const double a = opt.arrowLengthPt;
    if (xAxisVisible) {
        addLine({{0, axisY}, {W, axisY}}, PageLine::Role::Axis, opt.axisRgb, opt.axisWidth);
        if (opt.arrows) {
            addLine({{W - a, axisY - 0.6 * a}, {W, axisY}, {W - a, axisY + 0.6 * a}}, PageLine::Role::Arrow,
                    opt.axisRgb, opt.axisWidth);
        }
    }
    if (yAxisVisible) {
        addLine({{axisX, H}, {axisX, 0}}, PageLine::Role::Axis, opt.axisRgb, opt.axisWidth);
        if (opt.arrows) {
            addLine({{axisX - 0.6 * a, a}, {axisX, 0}, {axisX + 0.6 * a, a}}, PageLine::Role::Arrow, opt.axisRgb,
                    opt.axisWidth);
        }
    }

    // Ticks and labels. Without a visible axis the labels go along the nearest edge.
    const double tl = opt.tickLengthPt;
    double labelRowY = std::clamp(axisY, 0.0, H);
    double labelColX = std::clamp(axisX, 0.0, W);
    for (double t: ticksX) {
        double px = pageX(t);
        if (t == 0 || px < END_MARGIN_PT || px > W - END_MARGIN_PT) {
            continue;
        }
        if (xAxisVisible) {
            addLine({{px, axisY - tl}, {px, axisY + tl}}, PageLine::Role::Tick, opt.axisRgb, opt.axisWidth);
        }
        if (opt.labels && (xAxisVisible || opt.grid)) {
            bool below = labelRowY + tl + LABEL_GAP_PT + 8 < H;
            pg.labels.push_back({formatTick(t, stepX),
                                 {px, below ? labelRowY + tl + LABEL_GAP_PT : labelRowY - tl - LABEL_GAP_PT},
                                 below ? PageLabel::Align::TopCenter : PageLabel::Align::BottomCenter});
        }
    }
    for (double t: ticksY) {
        double py = pageY(t);
        if (t == 0 || py < END_MARGIN_PT || py > H - END_MARGIN_PT) {
            continue;
        }
        if (yAxisVisible) {
            addLine({{axisX - tl, py}, {axisX + tl, py}}, PageLine::Role::Tick, opt.axisRgb, opt.axisWidth);
        }
        if (opt.labels && (yAxisVisible || opt.grid)) {
            bool left = labelColX - tl - LABEL_GAP_PT > 12;
            pg.labels.push_back({formatTick(t, stepY),
                                 {left ? labelColX - tl - LABEL_GAP_PT : labelColX + tl + LABEL_GAP_PT, py},
                                 left ? PageLabel::Align::MiddleRight : PageLabel::Align::MiddleLeft});
        }
    }
    if (opt.labels && xAxisVisible && yAxisVisible) {
        pg.labels.push_back({"0", {axisX - LABEL_GAP_PT, axisY + LABEL_GAP_PT}, PageLabel::Align::TopRight});
    }
    if (opt.labels && xAxisVisible) {
        pg.labels.push_back({"x", {W, axisY - tl - LABEL_GAP_PT}, PageLabel::Align::BottomRight});
    }
    if (opt.labels && yAxisVisible) {
        pg.labels.push_back({"y", {axisX + tl + LABEL_GAP_PT, 0}, PageLabel::Align::TopLeft});
    }

    // Curves, sampled again at page resolution
    Geometry geometry = scene.compute(ev, Quality::page());
    const Rect box{0, 0, W, H};
    for (size_t i = 0; i < geometry.items.size(); i++) {
        for (const auto& line: geometry.items[i].lines) {
            Polyline page;
            page.reserve(line.size());
            for (const auto& p: line) {
                page.push_back(toPage(p));
            }
            for (auto& piece: clipToRect(page, box)) {
                auto simplified = simplifyRdp(piece, SIMPLIFY_TOLERANCE_PT);
                if (simplified.size() < 2) {
                    continue;
                }
                addLine(std::move(simplified), PageLine::Role::Curve, geometry.items[i].rgb, opt.curveWidth);
                pg.lines.back().item = i;
            }
        }
    }
    return pg;
}

}  // namespace xoj::graph
