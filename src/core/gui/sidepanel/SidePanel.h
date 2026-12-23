/*
 * Xournal++
 *
 * A panel that can be shown in the dock to the right of the page area
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>       // for string
#include <string_view>  // for string_view

#include <gtk/gtk.h>  // for GtkWidget

class SidePanel {
public:
    virtual ~SidePanel() = default;

    /// Stable key, e.g. "graph". Stored in the settings, never translated.
    virtual std::string_view getId() const = 0;
    /// Translated title shown in the header of the dock
    virtual std::string getTitle() const = 0;
    virtual const char* getIconName() const = 0;
    /// The root widget of the panel. The panel keeps a reference to it for its whole lifetime.
    virtual GtkWidget* getWidget() const = 0;

    /// Called after the panel became visible, e.g. to grab the focus
    virtual void onShown() {}
    /// Called after the panel was hidden or replaced by another panel
    virtual void onHidden() {}
};
