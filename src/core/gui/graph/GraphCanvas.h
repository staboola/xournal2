/*
 * Xournal++
 *
 * The live plot of the graph panel: drawing, pan and zoom
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>  // for GtkWidget

#include "graph/engine/GraphScene.h"  // for GraphScene, Geometry
#include "graph/engine/Viewport.h"    // for Viewport
#include "util/raii/GObjectSPtr.h"    // for WidgetSPtr

namespace xoj::graph::gui {

class GraphCanvas {
public:
    /// Draws `scene` in its viewport (scene.viewport), which the canvas changes on pan, zoom and resize
    explicit GraphCanvas(GraphScene& scene);
    ~GraphCanvas();

    GraphCanvas(const GraphCanvas&) = delete;
    GraphCanvas& operator=(const GraphCanvas&) = delete;

    GtkWidget* getWidget() const { return area.get(); }

    /// The scene changed: recompute the curves before the next frame
    void invalidate();

    /// Keeps one unit the same number of pixels on both axes (zoom is uniform, resizing keeps the aspect)
    void setEqualAspect(bool equal);
    bool hasEqualAspect() const { return equalAspect; }

    void zoom(double factor);  ///< About the centre
    void resetView();          ///< [-10, 10] with equal aspect

private:
    void draw(cairo_t* cr, int width, int height);
    void onResize(int width, int height);
    void onScroll(double px, double py, double dy, GdkModifierType state);

    GraphScene& scene;
    xoj::util::WidgetSPtr area;
    GtkGesture* dragGesture = nullptr;
    GtkGesture* zoomGesture = nullptr;

    Geometry geometry;
    bool dirty = true;
    bool sized = false;
    bool equalAspect = true;

    /// Viewport at the start of a drag or pinch
    Viewport gestureStart;
    double pinchCenterX = 0;
    double pinchCenterY = 0;
};

}  // namespace xoj::graph::gui
