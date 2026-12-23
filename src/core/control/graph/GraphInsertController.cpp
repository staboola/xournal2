#include "GraphInsertController.h"

#include <memory>   // for make_unique
#include <utility>  // for move

#include "control/Control.h"            // for Control
#include "control/settings/Settings.h"  // for Settings
#include "graph/engine/GraphExport.h"   // for exportToPage, PageGraph
#include "model/Font.h"                 // for XojFont
#include "model/Point.h"                // for Point
#include "model/Stroke.h"               // for Stroke, StrokeTool
#include "model/StrokeStyle.h"          // for parseStyle
#include "model/Text.h"                 // for Text
#include "util/Color.h"                 // for Color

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

}  // namespace xoj::graph
