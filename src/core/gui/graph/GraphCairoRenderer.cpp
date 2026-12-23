#include "GraphCairoRenderer.h"

#include <algorithm>  // for clamp, max
#include <cmath>      // for abs, floor, ceil
#include <cstdint>    // for uint32_t
#include <string>     // for string

#include <pango/pangocairo.h>  // for pango_cairo_create_layout

#include "graph/engine/AxisTicks.h"    // for niceStep, minorStep, formatTick
#include "graph/engine/GraphExport.h"  // for PageGraph
#include "graph/engine/GraphScene.h"   // for Geometry
#include "graph/engine/Viewport.h"     // for Viewport

namespace xoj::graph::gui {

static void setRgb(cairo_t* cr, uint32_t rgb) {
    cairo_set_source_rgb(cr, ((rgb >> 16) & 0xff) / 255.0, ((rgb >> 8) & 0xff) / 255.0, (rgb & 0xff) / 255.0);
}

/// Multiples of `step` in [min, max]
template <typename F>
static void forEachMultiple(double min, double max, double step, F f) {
    if (!(step > 0) || (max - min) / step > 2000) {
        return;
    }
    for (double k = std::ceil(min / step); k * step <= max; k += 1) {
        f(k * step);
    }
}

/// Snaps a coordinate to the centre of a device pixel, so that 1 px lines are sharp
static double crisp(double v) { return std::floor(v) + 0.5; }

static void drawLabel(cairo_t* cr, PangoLayout* layout, const std::string& text, double x, double y, double ax,
                      double ay, double maxX, double maxY) {
    pango_layout_set_text(layout, text.c_str(), -1);
    int w = 0;
    int h = 0;
    pango_layout_get_pixel_size(layout, &w, &h);
    double lx = std::clamp(x - ax * w, 2.0, std::max(2.0, maxX - w - 2));
    double ly = std::clamp(y - ay * h, 2.0, std::max(2.0, maxY - h - 2));

    // Halo so that labels stay readable on top of grid lines and curves
    cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
    cairo_rectangle(cr, lx - 1, ly, w + 2, h);
    cairo_fill(cr);
    setRgb(cr, 0x404040);
    cairo_move_to(cr, lx, ly);
    pango_cairo_show_layout(cr, layout);
}

void drawCanvas(cairo_t* cr, const Viewport& vp, const Geometry& geometry, const CanvasStyle& style) {
    const double w = vp.widthPx;
    const double h = vp.heightPx;

    cairo_save(cr);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_clip(cr);
    setRgb(cr, 0xffffff);
    cairo_paint(cr);

    if (!vp.isValid()) {
        cairo_restore(cr);
        return;
    }

    // Same step on both axes if the aspect is equal, so that the grid consists of squares
    const double stepX = niceStep(vp.width(), std::max(2, static_cast<int>(w / 80)));
    const double stepY = vp.hasEqualAspect() ? stepX : niceStep(vp.height(), std::max(2, static_cast<int>(h / 80)));

    cairo_set_line_width(cr, 1);
    if (style.grid) {
        // Minor grid
        setRgb(cr, 0xefefef);
        forEachMultiple(vp.xMin, vp.xMax, minorStep(stepX), [&](double x) {
            double px = crisp(vp.toScreenX(x));
            cairo_move_to(cr, px, 0);
            cairo_line_to(cr, px, h);
        });
        forEachMultiple(vp.yMin, vp.yMax, minorStep(stepY), [&](double y) {
            double py = crisp(vp.toScreenY(y));
            cairo_move_to(cr, 0, py);
            cairo_line_to(cr, w, py);
        });
        cairo_stroke(cr);

        // Major grid
        setRgb(cr, 0xd4d4d4);
        forEachMultiple(vp.xMin, vp.xMax, stepX, [&](double x) {
            double px = crisp(vp.toScreenX(x));
            cairo_move_to(cr, px, 0);
            cairo_line_to(cr, px, h);
        });
        forEachMultiple(vp.yMin, vp.yMax, stepY, [&](double y) {
            double py = crisp(vp.toScreenY(y));
            cairo_move_to(cr, 0, py);
            cairo_line_to(cr, w, py);
        });
        cairo_stroke(cr);
    }

    // Position of the axes; clamped to the border when the origin is outside of the view, for the labels
    const double axisPy = vp.toScreenY(0);
    const double axisPx = vp.toScreenX(0);
    const bool xAxisVisible = axisPy >= 0 && axisPy <= h;
    const bool yAxisVisible = axisPx >= 0 && axisPx <= w;

    if (style.axes) {
        setRgb(cr, 0x303030);
        cairo_set_line_width(cr, 1.5);
        if (xAxisVisible) {
            cairo_move_to(cr, 0, axisPy);
            cairo_line_to(cr, w, axisPy);
        }
        if (yAxisVisible) {
            cairo_move_to(cr, axisPx, 0);
            cairo_line_to(cr, axisPx, h);
        }
        cairo_stroke(cr);
    }

    // Curves
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, style.curveWidthPx);
    for (const auto& item: geometry.items) {
        if (item.lines.empty()) {
            continue;
        }
        setRgb(cr, item.rgb);
        for (const auto& line: item.lines) {
            if (line.size() < 2) {
                continue;
            }
            cairo_move_to(cr, vp.toScreenX(line[0].x), vp.toScreenY(line[0].y));
            for (size_t i = 1; i < line.size(); i++) {
                cairo_line_to(cr, vp.toScreenX(line[i].x), vp.toScreenY(line[i].y));
            }
            cairo_stroke(cr);
        }
    }

    // Tick labels, on top of everything
    if (style.axes) {
        PangoLayout* layout = pango_cairo_create_layout(cr);
        PangoFontDescription* font = pango_font_description_from_string("Sans 8");
        pango_layout_set_font_description(layout, font);
        pango_font_description_free(font);

        const double labelY = std::clamp(axisPy, 0.0, h);
        const double labelX = std::clamp(axisPx, 0.0, w);
        forEachMultiple(vp.xMin, vp.xMax, stepX, [&](double x) {
            if (x == 0) {
                return;
            }
            double px = vp.toScreenX(x);
            if (xAxisVisible) {
                cairo_set_line_width(cr, 1);
                setRgb(cr, 0x303030);
                cairo_move_to(cr, crisp(px), axisPy - 3);
                cairo_line_to(cr, crisp(px), axisPy + 3);
                cairo_stroke(cr);
            }
            drawLabel(cr, layout, formatTick(x, stepX), px, labelY + 4, 0.5, 0, w, h);
        });
        forEachMultiple(vp.yMin, vp.yMax, stepY, [&](double y) {
            if (y == 0) {
                return;
            }
            double py = vp.toScreenY(y);
            if (yAxisVisible) {
                cairo_set_line_width(cr, 1);
                setRgb(cr, 0x303030);
                cairo_move_to(cr, axisPx - 3, crisp(py));
                cairo_line_to(cr, axisPx + 3, crisp(py));
                cairo_stroke(cr);
            }
            drawLabel(cr, layout, formatTick(y, stepY), labelX - 5, py, 1, 0.5, w, h);
        });
        if (xAxisVisible && yAxisVisible) {
            drawLabel(cr, layout, "0", axisPx - 5, axisPy + 4, 1, 0, w, h);
        }
        g_object_unref(layout);
    }

    cairo_restore(cr);
}

void drawPageGraph(cairo_t* cr, const PageGraph& graph, const char* fontName, double fontSizePt) {
    cairo_save(cr);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (const PageLine& line: graph.lines) {
        if (line.pts.size() < 2) {
            continue;
        }
        setRgb(cr, line.rgb);
        cairo_set_line_width(cr, line.width);
        if (line.dashed) {
            const double dashes[] = {6 * line.width, 3 * line.width};
            cairo_set_dash(cr, dashes, 2, 0);
        } else {
            cairo_set_dash(cr, nullptr, 0, 0);
        }
        cairo_move_to(cr, line.pts[0].x, line.pts[0].y);
        for (size_t i = 1; i < line.pts.size(); i++) {
            cairo_line_to(cr, line.pts[i].x, line.pts[i].y);
        }
        cairo_stroke(cr);
    }

    if (!graph.labels.empty()) {
        PangoLayout* layout = pango_cairo_create_layout(cr);
        PangoFontDescription* font = pango_font_description_from_string(fontName);
        pango_font_description_set_absolute_size(font, fontSizePt * PANGO_SCALE);
        pango_layout_set_font_description(layout, font);
        pango_font_description_free(font);
        setRgb(cr, 0x000000);
        for (const PageLabel& label: graph.labels) {
            pango_layout_set_text(layout, label.text.c_str(), -1);
            PangoRectangle ink;
            PangoRectangle logical;
            pango_layout_get_extents(layout, &ink, &logical);
            const double w = logical.width / static_cast<double>(PANGO_SCALE);
            const double h = logical.height / static_cast<double>(PANGO_SCALE);
            double fx = 0;
            double fy = 0;
            switch (label.align) {
                case PageLabel::Align::TopLeft:
                    break;
                case PageLabel::Align::TopCenter:
                    fx = 0.5;
                    break;
                case PageLabel::Align::TopRight:
                    fx = 1;
                    break;
                case PageLabel::Align::MiddleLeft:
                    fy = 0.5;
                    break;
                case PageLabel::Align::MiddleRight:
                    fx = 1;
                    fy = 0.5;
                    break;
                case PageLabel::Align::BottomLeft:
                    fy = 1;
                    break;
                case PageLabel::Align::BottomCenter:
                    fx = 0.5;
                    fy = 1;
                    break;
                case PageLabel::Align::BottomRight:
                    fx = 1;
                    fy = 1;
                    break;
            }
            cairo_move_to(cr, label.anchor.x - fx * w, label.anchor.y - fy * h);
            pango_cairo_show_layout(cr, layout);
        }
        g_object_unref(layout);
    }
    cairo_restore(cr);
}

}  // namespace xoj::graph::gui
