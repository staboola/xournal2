#include "Viewport.h"

#include <algorithm>  // for clamp
#include <cmath>      // for isfinite, abs

namespace xoj::graph {

Viewport Viewport::standard(int widthPx, int heightPx) {
    Viewport vp;
    vp.widthPx = std::max(widthPx, 1);
    vp.heightPx = std::max(heightPx, 1);
    vp.setEqualAspect();
    return vp;
}

void Viewport::zoomAt(double px, double py, double factor) {
    if (!(factor > 0) || !std::isfinite(factor)) {
        return;
    }
    // Limit the zoom so that the ranges stay in [MIN_RANGE, MAX_RANGE]
    double maxFactor = std::min(width(), height()) / MIN_RANGE;
    double minFactor = std::max(width(), height()) / MAX_RANGE;
    factor = std::clamp(factor, std::min(minFactor, 1.0), std::max(maxFactor, 1.0));

    Vec2 anchor = toMath({px, py});
    xMin = anchor.x - (anchor.x - xMin) / factor;
    xMax = anchor.x + (xMax - anchor.x) / factor;
    yMin = anchor.y - (anchor.y - yMin) / factor;
    yMax = anchor.y + (yMax - anchor.y) / factor;
}

void Viewport::panPx(double dx, double dy) {
    double mx = dx / pxPerUnitX();
    double my = dy / pxPerUnitY();
    xMin -= mx;
    xMax -= mx;
    yMin += my;
    yMax += my;
}

void Viewport::setEqualAspect() {
    double cy = (yMin + yMax) / 2;
    double half = width() / widthPx * heightPx / 2;
    yMin = cy - half;
    yMax = cy + half;
}

bool Viewport::hasEqualAspect() const {
    return std::abs(pxPerUnitX() - pxPerUnitY()) <= 1e-9 * std::max(pxPerUnitX(), pxPerUnitY());
}

void Viewport::resize(int newWidthPx, int newHeightPx) {
    newWidthPx = std::max(newWidthPx, 1);
    newHeightPx = std::max(newHeightPx, 1);
    double cx = (xMin + xMax) / 2;
    double cy = (yMin + yMax) / 2;
    double halfW = width() / widthPx * newWidthPx / 2;
    double halfH = height() / heightPx * newHeightPx / 2;
    xMin = cx - halfW;
    xMax = cx + halfW;
    yMin = cy - halfH;
    yMax = cy + halfH;
    widthPx = newWidthPx;
    heightPx = newHeightPx;
}

bool Viewport::isValid() const {
    return std::isfinite(xMin) && std::isfinite(xMax) && std::isfinite(yMin) && std::isfinite(yMax) && xMax > xMin &&
           yMax > yMin && widthPx > 0 && heightPx > 0;
}

}  // namespace xoj::graph
