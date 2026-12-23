#include "GraphCanvas.h"

#include <cmath>  // for pow

#include "util/gtk4_helper.h"  // for gtk_drawing_area_set_draw_func

#include "GraphCairoRenderer.h"  // for drawCanvas

namespace xoj::graph::gui {

/// Zoom factor of one step of the mouse wheel / the zoom buttons
constexpr double ZOOM_STEP = 1.25;

GraphCanvas::GraphCanvas(GraphScene& scene): scene(scene) {
    area.reset(gtk_drawing_area_new(), xoj::util::adopt);
    gtk_widget_set_hexpand(area.get(), true);
    gtk_widget_set_vexpand(area.get(), true);
    gtk_widget_set_size_request(area.get(), 160, 160);

    gtk_drawing_area_set_draw_func(
            GTK_DRAWING_AREA(area.get()),
            +[](GtkDrawingArea*, cairo_t* cr, int w, int h, gpointer self) {
                static_cast<GraphCanvas*>(self)->draw(cr, w, h);
            },
            this, nullptr);

#if GTK_MAJOR_VERSION == 3
    g_signal_connect(area.get(), "size-allocate", G_CALLBACK(+[](GtkWidget*, GdkRectangle* alloc, gpointer self) {
                         static_cast<GraphCanvas*>(self)->onResize(alloc->width, alloc->height);
                     }),
                     this);

    gtk_widget_add_events(area.get(), GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK | GDK_BUTTON_PRESS_MASK |
                                              GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK | GDK_TOUCH_MASK);
    g_signal_connect(area.get(), "scroll-event", G_CALLBACK(+[](GtkWidget*, GdkEventScroll* e, gpointer self) {
                         double dy = 0;
                         if (e->direction == GDK_SCROLL_UP) {
                             dy = -1;
                         } else if (e->direction == GDK_SCROLL_DOWN) {
                             dy = 1;
                         } else if (e->direction == GDK_SCROLL_SMOOTH) {
                             dy = e->delta_y;
                         }
                         static_cast<GraphCanvas*>(self)->onScroll(e->x, e->y, dy,
                                                                   static_cast<GdkModifierType>(e->state));
                         return TRUE;
                     }),
                     this);

    dragGesture = gtk_gesture_drag_new(area.get());
    zoomGesture = gtk_gesture_zoom_new(area.get());
#else
    g_signal_connect(area.get(), "resize", G_CALLBACK(+[](GtkDrawingArea*, int w, int h, gpointer self) {
                         static_cast<GraphCanvas*>(self)->onResize(w, h);
                     }),
                     this);
    dragGesture = gtk_gesture_drag_new();
    zoomGesture = gtk_gesture_zoom_new();
    gtk_widget_add_controller(area.get(), GTK_EVENT_CONTROLLER(g_object_ref(dragGesture)));
    gtk_widget_add_controller(area.get(), GTK_EVENT_CONTROLLER(g_object_ref(zoomGesture)));
#endif
    // Pen, mouse and touch
    gtk_gesture_single_set_touch_only(GTK_GESTURE_SINGLE(dragGesture), false);
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(dragGesture), 0);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(dragGesture), GTK_PHASE_BUBBLE);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(zoomGesture), GTK_PHASE_BUBBLE);

    g_signal_connect(dragGesture, "drag-begin", G_CALLBACK(+[](GtkGestureDrag*, double, double, gpointer d) {
                         auto* self = static_cast<GraphCanvas*>(d);
                         self->gestureStart = self->scene.viewport;
                     }),
                     this);
    g_signal_connect(dragGesture, "drag-update", G_CALLBACK(+[](GtkGestureDrag*, double dx, double dy, gpointer d) {
                         auto* self = static_cast<GraphCanvas*>(d);
                         Viewport vp = self->gestureStart;
                         // The window size may have changed during the drag
                         vp.resize(self->scene.viewport.widthPx, self->scene.viewport.heightPx);
                         vp.panPx(dx, dy);
                         self->scene.viewport = vp;
                         self->invalidate();
                     }),
                     this);

    g_signal_connect(zoomGesture, "begin", G_CALLBACK(+[](GtkGesture* g, GdkEventSequence*, gpointer d) {
                         auto* self = static_cast<GraphCanvas*>(d);
                         // Pinching replaces panning
                         gtk_event_controller_reset(GTK_EVENT_CONTROLLER(self->dragGesture));
                         self->gestureStart = self->scene.viewport;
                         gtk_gesture_get_bounding_box_center(g, &self->pinchCenterX, &self->pinchCenterY);
                     }),
                     this);
    g_signal_connect(zoomGesture, "scale-changed", G_CALLBACK(+[](GtkGestureZoom*, double scale, gpointer d) {
                         auto* self = static_cast<GraphCanvas*>(d);
                         if (!(scale > 0)) {
                             return;
                         }
                         Viewport vp = self->gestureStart;
                         vp.zoomAt(self->pinchCenterX, self->pinchCenterY, scale);
                         if (vp.isValid()) {
                             self->scene.viewport = vp;
                             self->invalidate();
                         }
                     }),
                     this);
}

GraphCanvas::~GraphCanvas() {
    g_signal_handlers_disconnect_by_data(area.get(), this);
    g_signal_handlers_disconnect_by_data(dragGesture, this);
    g_signal_handlers_disconnect_by_data(zoomGesture, this);
    // The draw function points to this object: make sure that the area is never drawn again
#if GTK_MAJOR_VERSION == 3
    if (GtkWidget* parent = gtk_widget_get_parent(area.get())) {
        gtk_container_remove(GTK_CONTAINER(parent), area.get());
    }
#else
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area.get()), nullptr, nullptr, nullptr);
#endif
    g_object_unref(dragGesture);
    g_object_unref(zoomGesture);
}

void GraphCanvas::invalidate() {
    dirty = true;
    gtk_widget_queue_draw(area.get());
}

void GraphCanvas::draw(cairo_t* cr, int width, int height) {
    if (width != scene.viewport.widthPx || height != scene.viewport.heightPx) {
        onResize(width, height);
    }
    // Several changes between two frames (slider drags, typing) are merged into one computation
    if (dirty) {
        geometry = scene.compute(scene.viewport);
        dirty = false;
    }
    CanvasStyle style;
    style.grid = scene.showGrid;
    style.axes = scene.showAxes;
    drawCanvas(cr, scene.viewport, geometry, style);
}

void GraphCanvas::onResize(int width, int height) {
    if (width <= 1 || height <= 1) {
        return;
    }
    if (!sized) {
        // First allocation: the standard view for this size
        sized = true;
        scene.viewport = Viewport::standard(width, height);
    } else if (width != scene.viewport.widthPx || height != scene.viewport.heightPx) {
        scene.viewport.resize(width, height);
    } else {
        return;
    }
    dirty = true;
}

void GraphCanvas::onScroll(double px, double py, double dy, GdkModifierType state) {
    if (dy == 0) {
        return;
    }
    const double factor = std::pow(ZOOM_STEP, -dy);
    Viewport vp = scene.viewport;
    if (!equalAspect && (state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK))) {
        // Zoom one axis only: Shift = y, Ctrl = x
        if (state & GDK_SHIFT_MASK) {
            const double y = vp.toMathY(py);
            vp.yMin = y - (y - vp.yMin) / factor;
            vp.yMax = y + (vp.yMax - y) / factor;
        } else {
            const double x = vp.toMathX(px);
            vp.xMin = x - (x - vp.xMin) / factor;
            vp.xMax = x + (vp.xMax - x) / factor;
        }
    } else {
        vp.zoomAt(px, py, factor);
    }
    if (vp.isValid()) {
        scene.viewport = vp;
        invalidate();
    }
}

void GraphCanvas::zoom(double factor) {
    Viewport vp = scene.viewport;
    vp.zoomAt(vp.widthPx / 2.0, vp.heightPx / 2.0, factor);
    if (vp.isValid()) {
        scene.viewport = vp;
        invalidate();
    }
}

void GraphCanvas::resetView() {
    scene.viewport = Viewport::standard(scene.viewport.widthPx, scene.viewport.heightPx);
    if (!equalAspect) {
        // Keep the standard ranges, but without the restriction to equal units
        scene.viewport.yMin = -10;
        scene.viewport.yMax = 10;
    }
    invalidate();
}

void GraphCanvas::setEqualAspect(bool equal) {
    equalAspect = equal;
    if (equal && !scene.viewport.hasEqualAspect()) {
        scene.viewport.setEqualAspect();
        invalidate();
    }
}

}  // namespace xoj::graph::gui
