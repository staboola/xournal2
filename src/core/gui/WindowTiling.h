/*
 * Xournal++
 *
 * Place the main window on the left or right half of its monitor
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>     // for optional
#include <string_view>  // for string_view

#include <gtk/gtk.h>  // for GtkWindow, GdkRectangle

namespace xoj::gui {

enum class TileSide { Left, Right };

/**
 * @brief Parse "left" or "right" (as used by the --tile option and the win.tile-window action)
 * @return std::nullopt if the string is neither
 */
std::optional<TileSide> tileSideFromString(std::string_view s);

/**
 * @brief Compute the position and size to give to a window so that it covers one half of the work area.
 * The two halves together cover exactly the work area, even if its width is odd.
 * @param workarea The work area of the monitor (in root window coordinates)
 * @param frameW, frameH The size taken by the window manager's decorations (frame size minus client size)
 * @return x, y: position of the frame. width, height: size of the client area (as for gtk_window_resize)
 */
GdkRectangle computeTileRect(const GdkRectangle& workarea, TileSide side, int frameW, int frameH);

/**
 * @brief Whether the windowing system lets applications position their windows (false on Wayland)
 * @param win may be nullptr: the default display is then used
 */
bool canPositionWindows(GtkWindow* win);

/**
 * @brief Move and resize the window so it covers the left or right half of the monitor it is on.
 * Leaves fullscreen and unmaximizes the window first. If the window is not mapped yet, this is done once it is.
 * On Wayland, an explanation is shown to the user (once per session) and nothing is done.
 */
void tileWindow(GtkWindow* win, TileSide side);

}  // namespace xoj::gui
