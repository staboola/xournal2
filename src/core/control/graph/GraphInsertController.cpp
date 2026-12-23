#include "GraphInsertController.h"

#include <cmath>    // for ceil
#include <memory>   // for make_unique
#include <string>   // for string
#include <utility>  // for move

#include "control/Control.h"               // for Control
#include "control/settings/Settings.h"     // for Settings
#include "graph/engine/GraphExport.h"      // for exportToPage, PageGraph
#include "gui/graph/GraphCairoRenderer.h"  // for drawPageGraph
#include "model/Font.h"                    // for XojFont
#include "model/Image.h"                   // for Image
#include "model/Point.h"                   // for Point
#include "model/Stroke.h"                  // for Stroke, StrokeTool
#include "model/StrokeStyle.h"             // for parseStyle
#include "model/Text.h"                    // for Text
#include "util/Color.h"                    // for Color
#include "util/raii/CairoWrappers.h"       // for CairoSurfaceSPtr, CairoSPtr

namespace xoj::graph {

/// Font size of the tick labels in points
constexpr double LABEL_FONT_SIZE = 8;

static Color toColor(uint32_t rgb) { return Color(0xff000000U | (rgb & 0xffffffU)); }

/// Fraction of the text box (horizontal, vertical) that is left of / above the anchor
static std::pair<double, double> alignmentOffset(PageLabel::Align a) {
    using A = PageLabel::Align;
    switch (a) {
        case A::TopLeft:
            return {0, 0};
        case A::TopCenter:
            return {0.5, 0};
        case A::TopRight:
            return {1, 0};
        case A::MiddleLeft:
            return {0, 0.5};
        case A::MiddleRight:
            return {1, 0.5};
        case A::BottomLeft:
            return {0, 1};
        case A::BottomCenter:
            return {0.5, 1};
        case A::BottomRight:
            return {1, 1};
    }
    return {0, 0};
}

auto GraphInsertController::createElements(const PageGraph& graph, const XojFont& font) -> std::vector<ElementPtr> {
    std::vector<ElementPtr> elements;
    elements.reserve(graph.lines.size() + graph.labels.size());

    for (const PageLine& line: graph.lines) {
        if (line.pts.size() < 2) {
            continue;
        }
        auto stroke = std::make_unique<Stroke>();
        stroke->setToolType(StrokeTool::PEN);
        stroke->setWidth(line.width);
        stroke->setColor(toColor(line.rgb));
        if (line.dashed) {
            stroke->setLineStyle(StrokeStyle::parseStyle("dash"));
        }
        std::vector<Point> points;
        points.reserve(line.pts.size());
        for (const Vec2& p: line.pts) {
            points.emplace_back(p.x, p.y, Point::NO_PRESSURE);
        }
        stroke->setPointVector(std::move(points));
        elements.push_back(std::move(stroke));
    }

    XojFont labelFont(font.getName(), LABEL_FONT_SIZE);
    for (const PageLabel& label: graph.labels) {
        auto text = std::make_unique<Text>();
        text->setFont(labelFont);
        text->setColor(toColor(0x000000));
        text->setText(label.text);
        const auto& box = text->getBoundingBox();
        auto [fx, fy] = alignmentOffset(label.align);
        text->move(label.anchor.x - fx * box.width, label.anchor.y - fy * box.height);
        elements.push_back(std::move(text));
    }
    return elements;
}

void GraphInsertController::insertAsStrokes(Control* control, const GraphScene& scene, const Viewport& vp,
                                            const ExportOptions& options) {
    PageGraph graph = exportToPage(scene, vp, options);
    control->insertElementsAsFloatingSelection(createElements(graph, control->getSettings()->getFont()));
}

void GraphInsertController::insertAsImage(Control* control, const GraphScene& scene, const Viewport& vp,
                                          const ExportOptions& options) {
    /// Pixels per point of the image
    constexpr double SCALE = 3;

    PageGraph graph = exportToPage(scene, vp, options);
    const int w = static_cast<int>(std::ceil(graph.width * SCALE));
    const int h = static_cast<int>(std::ceil(graph.height * SCALE));
    if (w <= 0 || h <= 0) {
        return;
    }

    xoj::util::CairoSurfaceSPtr surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h), xoj::util::adopt);
    {
        xoj::util::CairoSPtr cr(cairo_create(surface.get()), xoj::util::adopt);
        cairo_scale(cr.get(), SCALE, SCALE);
        xoj::graph::gui::drawPageGraph(cr.get(), graph, control->getSettings()->getFont().getName().c_str(),
                                       LABEL_FONT_SIZE);
    }
    cairo_surface_flush(surface.get());

    std::string png;
    auto write = +[](void* closure, const unsigned char* data, unsigned int length) -> cairo_status_t {
        static_cast<std::string*>(closure)->append(reinterpret_cast<const char*>(data), length);
        return CAIRO_STATUS_SUCCESS;
    };
    if (cairo_surface_write_to_png_stream(surface.get(), write, &png) != CAIRO_STATUS_SUCCESS) {
        g_warning("GraphInsertController: could not encode the graph as PNG");
        return;
    }

    auto image = std::make_unique<Image>();
    image->setImage(std::move(png));
    // The natural size of the image is its size in pixels
    image->setTransformation(xoj::util::Matrix::SCALING(1 / SCALE, 1 / SCALE));

    std::vector<ElementPtr> elements;
    elements.push_back(std::move(image));
    control->insertElementsAsFloatingSelection(std::move(elements));
}

}  // namespace xoj::graph
