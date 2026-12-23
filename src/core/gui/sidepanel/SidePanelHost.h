/*
 * Xournal++
 *
 * The dock to the right of the page area, which shows one SidePanel at a time
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <functional>   // for function
#include <memory>       // for unique_ptr
#include <string_view>  // for string_view
#include <vector>       // for vector

#include <gtk/gtk.h>  // for GtkWidget, GtkBox, GtkStack

#include "util/raii/GObjectSPtr.h"  // for WidgetSPtr

class Control;
class SidePanel;

/**
 * Puts the page area (winXournal) and the dock into a horizontal GtkPaned. The page area stays the first child of the
 * paned all the time, so it is never reparented after construction.
 *
 * Because of a GTK bug, a hidden child of a GtkPaned leaves a dead touch region where the handle was. Hence the dock
 * is removed from the paned when hidden and packed again when shown (see MainWindow::setSidebarVisible).
 */
class SidePanelHost {
public:
    /// Moves winXournal from its parent (if any) into a new paned that is appended to boxContents
    SidePanelHost(Control* control, GtkBox* boxContents, GtkWidget* winXournal);
    ~SidePanelHost();

    SidePanelHost(const SidePanelHost&) = delete;
    SidePanelHost& operator=(const SidePanelHost&) = delete;

    /// Adds a page to the stack of the dock, named by panel->getId()
    void addPanel(std::unique_ptr<SidePanel> panel);

    /// Shows the dock with the panel `id`
    void showPanel(std::string_view id);
    void hide();

    /// For toggle actions: shown = true shows the panel, false hides the dock if `id` is the panel shown
    void setPanelShown(std::string_view id, bool shown);

    bool isShown() const;
    /// True if the dock is shown with the panel `id`
    bool isPanelShown(std::string_view id) const;
    /// The panel that is (or would be) shown in the dock, empty if there are no panels
    std::string_view getActivePanelId() const;
    SidePanel* getPanel(std::string_view id) const;

    /// Stores the current width of the dock in the settings (if it is shown)
    void saveSize();

    /// Called with (id, shown) whenever a panel is shown or hidden, e.g. to update the state of an action
    void setStateListener(std::function<void(std::string_view id, bool shown)> listener);

    /// Shows the dock if the settings say so. To be called once, after all panels are added.
    void restoreFromSettings();

private:
    void pack();
    void unpack();
    void updatePanedPosition();
    void updateHeader();
    void onVisibleChildChanged();
    void notify(std::string_view id, bool shown);

    Control* control;

    xoj::util::WidgetSPtr paned;
    xoj::util::WidgetSPtr hostBox;
    xoj::util::WidgetSPtr winXournal;
    GtkStack* stack = nullptr;
    GtkWidget* switcher = nullptr;
    GtkLabel* titleLabel = nullptr;

    std::vector<std::unique_ptr<SidePanel>> panels;
    std::function<void(std::string_view, bool)> stateListener;

    /// The panel shown in the stack, so that changing it can call onHidden() of the previous one
    SidePanel* activePanel = nullptr;
    bool shown = false;
    /// One-shot "size-allocate" handler that sets the position of the paned once its width is known
    gulong pendingAllocHandler = 0;
    /// Set while the host switches the stack itself (no listener calls from the notify handler)
    bool switching = false;
};
