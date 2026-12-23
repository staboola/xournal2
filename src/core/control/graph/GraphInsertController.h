/*
 * Xournal++
 *
 * Inserts a graph of the graph panel into the current page
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

#include "model/Element.h"  // for ElementPtr

class Control;
class XojFont;

namespace xoj::graph {
class GraphScene;
struct Viewport;
struct ExportOptions;
struct PageGraph;
}  // namespace xoj::graph

namespace xoj::graph {

/**
 * Turns graphs into page elements. Inserted graphs are ordinary strokes and texts: they cannot be opened in the graph
 * panel again (this would need metadata on elements, i.e. a change of the file format).
 */
class GraphInsertController {
public:
    /**
     * Strokes for the lines (bottom to top: grid, axes, arrows, ticks, curves) and editable texts for the labels,
     * with the top left corner of the graph at (0, 0)
     */
    static std::vector<ElementPtr> createElements(const PageGraph& graph, const XojFont& font);

    /// Inserts the part `vp` of the scene as strokes and texts, as one undo step, selected
    static void insertAsStrokes(Control* control, const GraphScene& scene, const Viewport& vp,
                                const ExportOptions& options);

    /// The same graph as one PNG image (3 pixels per point), e.g. for programs that cannot read the strokes
    static void insertAsImage(Control* control, const GraphScene& scene, const Viewport& vp,
                              const ExportOptions& options);
};

}  // namespace xoj::graph
