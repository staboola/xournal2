#include "WindowTiling.h"

#include <algorithm>  // for max

#include <gdk/gdk.h>  // for gdk_display_get_monitor_at_window, ...

#ifdef GDK_WINDOWING_WAYLAND
#include <gdk/gdkwayland.h>  // for GDK_IS_WAYLAND_DISPLAY
#endif

#include "util/XojMsgBox.h"         // for XojMsgBox
#include "util/i18n.h"              // for _
#include "util/raii/GObjectSPtr.h"  // for GObjectSPtr

namespace xoj::gui {

auto tileSideFromString(std::string_view s) -> std::optional<TileSide> {
    if (s == "left") {
        return TileSide::Left;
    }
    if (s == "right") {
        return TileSide::Right;
    }
    return std::nullopt;
}

auto computeTileRect(const GdkRectangle& workarea, TileSide side, int frameW, int frameH) -> GdkRectangle {
    // The left half gets the rounded down width, so that both halves add up to the work area width
    const int leftW = workarea.width / 2;
    const int frameWidth = side == TileSide::Left ? leftW : workarea.width - leftW;
    const int x = side == TileSide::Left ? workarea.x : workarea.x + leftW;
    return GdkRectangle{x, workarea.y, std::max(1, frameWidth - std::max(0, frameW)),
                        std::max(1, workarea.height - std::max(0, frameH))};
}

auto canPositionWindows(GtkWindow* win) -> bool {
#ifdef GDK_WINDOWING_WAYLAND
    GdkDisplay* display = win ? gtk_widget_get_display(GTK_WIDGET(win)) : gdk_display_get_default();
    if (display && GDK_IS_WAYLAND_DISPLAY(display)) {
        return false;
    }
#endif
    return true;
}

namespace {
void doTile(GtkWindow* win, TileSide side) {
    GdkWindow* gdkWin = gtk_widget_get_window(GTK_WIDGET(win));
    if (!gdkWin) {
        return;
    }
    GdkMonitor* monitor = gdk_display_get_monitor_at_window(gdk_window_get_display(gdkWin), gdkWin);
    if (!monitor) {
        return;
    }
    GdkRectangle workarea;
    gdk_monitor_get_workarea(monitor, &workarea);

    // Size of the window manager's decorations (zero with client-side decorations or without a window manager)
    GdkRectangle frame;
    gdk_window_get_frame_extents(gdkWin, &frame);
    int clientW = 0;
    int clientH = 0;
    gtk_window_get_size(win, &clientW, &clientH);

    GdkRectangle r = computeTileRect(workarea, side, frame.width - clientW, frame.height - clientH);
    gtk_window_move(win, r.x, r.y);
    gtk_window_resize(win, r.width, r.height);
}
struct DeferredTile {
    xoj::util::GObjectSPtr<GtkWindow> win;
    TileSide side;
};

auto deferredTileCallback(gpointer data) -> gboolean {
    auto* d = static_cast<DeferredTile*>(data);
    doTile(d->win.get(), d->side);
    return G_SOURCE_REMOVE;
}

auto mapEventCallback(GtkWidget* w, GdkEvent*, gpointer sideAsPtr) -> gboolean {
    // One-shot handler
    g_signal_handlers_disconnect_by_func(w, reinterpret_cast<gpointer>(mapEventCallback), sideAsPtr);

    // Let the window manager finish placing and decorating the window first
    auto side = static_cast<TileSide>(GPOINTER_TO_INT(sideAsPtr));
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, deferredTileCallback,
                    new DeferredTile{xoj::util::GObjectSPtr<GtkWindow>(GTK_WINDOW(w), xoj::util::ref), side},
                    [](gpointer d) { delete static_cast<DeferredTile*>(d); });
    return GDK_EVENT_PROPAGATE;
}
}  // namespace

void tileWindow(GtkWindow* win, TileSide side) {
    if (!canPositionWindows(win)) {
        static bool shown = false;
        if (!shown) {
            shown = true;
            XojMsgBox::showMessageToUser(win,
                                         _("Your desktop does not allow applications to place windows. Use your "
                                           "desktop's own window snapping instead."),
                                         GTK_MESSAGE_INFO);
        }
        return;
    }

    gtk_window_unfullscreen(win);
    gtk_window_unmaximize(win);

    if (gtk_widget_get_mapped(GTK_WIDGET(win))) {
        doTile(win, side);
        return;
    }

    // Not mapped yet: wait for the window manager to show it (frame extents are only known then)
    g_signal_connect(win, "map-event", G_CALLBACK(mapEventCallback), GINT_TO_POINTER(static_cast<int>(side)));
}

}  // namespace xoj::gui
