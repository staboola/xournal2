#include "SidePanelHost.h"

#include <algorithm>  // for max, min, find_if
#include <utility>    // for move

#include <glib-object.h>  // for g_signal_connect, g_signal_handler_disconnect

#include "control/Control.h"            // for Control
#include "control/settings/Settings.h"  // for Settings
#include "util/gtk4_helper.h"           // for gtk_box_append, gtk_paned_set_start_child
#include "util/i18n.h"                  // for _

#include "SidePanel.h"  // for SidePanel

/// The page area keeps at least this width when the dock is shown
constexpr int MIN_PAGE_AREA_WIDTH = 200;

SidePanelHost::SidePanelHost(Control* control, GtkBox* boxContents, GtkWidget* winXournal): control(control) {
    this->winXournal.reset(winXournal, xoj::util::ref);

    paned.reset(gtk_paned_new(GTK_ORIENTATION_HORIZONTAL), xoj::util::adopt);
    gtk_widget_set_hexpand(paned.get(), true);
    gtk_widget_set_vexpand(paned.get(), true);

    if (GtkWidget* parent = gtk_widget_get_parent(winXournal); parent) {
#if GTK_MAJOR_VERSION == 3
        gtk_container_remove(GTK_CONTAINER(parent), winXournal);
#else
        gtk_widget_unparent(winXournal);
#endif
    }

#if GTK_MAJOR_VERSION == 3
    gtk_paned_pack1(GTK_PANED(paned.get()), winXournal, true, false);
#else
    gtk_paned_set_start_child(GTK_PANED(paned.get()), winXournal);
    gtk_paned_set_resize_start_child(GTK_PANED(paned.get()), true);
    gtk_paned_set_shrink_start_child(GTK_PANED(paned.get()), false);
#endif
    gtk_box_append(boxContents, paned.get());

    // The dock: header [switcher | title | close] above the stack of panels
    hostBox.reset(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), xoj::util::adopt);
    gtk_widget_add_css_class(hostBox.get(), "sidePanelHost");
    gtk_widget_set_size_request(hostBox.get(), Settings::MIN_SIDE_PANEL_WIDTH, -1);

    GtkWidget* header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_start(header, 6);
    gtk_widget_set_margin_end(header, 2);
    gtk_widget_set_margin_top(header, 2);
    gtk_widget_set_margin_bottom(header, 2);

    stack = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(stack, GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_widget_set_vexpand(GTK_WIDGET(stack), true);

    switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), stack);
    gtk_box_append(GTK_BOX(header), switcher);

    titleLabel = GTK_LABEL(gtk_label_new(nullptr));
    gtk_label_set_xalign(titleLabel, 0.0);
    gtk_label_set_ellipsize(titleLabel, PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(GTK_WIDGET(titleLabel), true);
    gtk_box_append(GTK_BOX(header), GTK_WIDGET(titleLabel));

#if GTK_MAJOR_VERSION == 3
    GtkWidget* closeButton = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(closeButton), GTK_RELIEF_NONE);
#else
    GtkWidget* closeButton = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_button_set_has_frame(GTK_BUTTON(closeButton), false);
#endif
    gtk_widget_set_tooltip_text(closeButton, _("Close panel"));
    g_signal_connect(closeButton, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer self) { static_cast<SidePanelHost*>(self)->hide(); }), this);
    gtk_box_append(GTK_BOX(header), closeButton);

    gtk_box_append(GTK_BOX(hostBox.get()), header);
    gtk_box_append(GTK_BOX(hostBox.get()), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_box_append(GTK_BOX(hostBox.get()), GTK_WIDGET(stack));

    g_signal_connect(stack, "notify::visible-child", G_CALLBACK(+[](GObject*, GParamSpec*, gpointer self) {
                         static_cast<SidePanelHost*>(self)->onVisibleChildChanged();
                     }),
                     this);

#if GTK_MAJOR_VERSION == 3
    gtk_widget_show_all(paned.get());
    // Panels added later manage the visibility of their own widgets
    gtk_widget_show_all(hostBox.get());
#endif
    updateHeader();
}

SidePanelHost::~SidePanelHost() {
    if (pendingAllocHandler != 0) {
        g_signal_handler_disconnect(paned.get(), pendingAllocHandler);
    }
    saveSize();
    // The stack may outlive this object (it is referenced by the window): no more callbacks into it
    g_signal_handlers_disconnect_by_data(stack, this);
}

void SidePanelHost::addPanel(std::unique_ptr<SidePanel> panel) {
    std::string id(panel->getId());
    std::string title = panel->getTitle();
    GtkWidget* w = panel->getWidget();

    SidePanel* raw = panel.get();
    panels.push_back(std::move(panel));

    switching = true;
#if GTK_MAJOR_VERSION == 3
    gtk_stack_add_titled(stack, w, id.c_str(), title.c_str());
    gtk_container_child_set(GTK_CONTAINER(stack), w, "icon-name", raw->getIconName(), nullptr);
    gtk_widget_show(w);
#else
    GtkStackPage* page = gtk_stack_add_titled(stack, w, id.c_str(), title.c_str());
    gtk_stack_page_set_icon_name(page, raw->getIconName());
#endif
    switching = false;

    if (!activePanel) {
        activePanel = raw;
        gtk_stack_set_visible_child(stack, w);
    }
    updateHeader();
}

auto SidePanelHost::getPanel(std::string_view id) const -> SidePanel* {
    auto it = std::find_if(panels.begin(), panels.end(), [id](const auto& p) { return p->getId() == id; });
    return it == panels.end() ? nullptr : it->get();
}

auto SidePanelHost::isShown() const -> bool { return shown; }

auto SidePanelHost::isPanelShown(std::string_view id) const -> bool {
    return shown && activePanel && activePanel->getId() == id;
}

auto SidePanelHost::getActivePanelId() const -> std::string_view {
    return activePanel ? activePanel->getId() : std::string_view();
}

void SidePanelHost::setStateListener(std::function<void(std::string_view, bool)> listener) {
    stateListener = std::move(listener);
}

void SidePanelHost::notify(std::string_view id, bool shownNow) {
    if (stateListener) {
        stateListener(id, shownNow);
    }
}

void SidePanelHost::showPanel(std::string_view id) {
    SidePanel* panel = getPanel(id);
    if (!panel) {
        g_warning("SidePanelHost: no panel \"%.*s\"", static_cast<int>(id.size()), id.data());
        return;
    }

    SidePanel* previous = activePanel;
    if (previous != panel) {
        switching = true;
        gtk_stack_set_visible_child(stack, panel->getWidget());
        switching = false;
        activePanel = panel;
        updateHeader();
    }
    control->getSettings()->setSidePanelActive(std::string(id));

    if (shown && previous == panel) {
        panel->onShown();
        return;
    }

    if (shown && previous) {
        previous->onHidden();
        notify(previous->getId(), false);
    }
    if (!shown) {
        pack();
    }
    panel->onShown();
    notify(panel->getId(), true);
}

void SidePanelHost::hide() {
    if (!shown) {
        return;
    }
    saveSize();
    unpack();
    if (activePanel) {
        activePanel->onHidden();
        notify(activePanel->getId(), false);
    }
}

void SidePanelHost::setPanelShown(std::string_view id, bool show) {
    if (show) {
        showPanel(id);
    } else if (isPanelShown(id)) {
        hide();
    }
}

void SidePanelHost::pack() {
#if GTK_MAJOR_VERSION == 3
    gtk_paned_pack2(GTK_PANED(paned.get()), hostBox.get(), false, false);
#else
    gtk_paned_set_end_child(GTK_PANED(paned.get()), hostBox.get());
    gtk_paned_set_resize_end_child(GTK_PANED(paned.get()), false);
    gtk_paned_set_shrink_end_child(GTK_PANED(paned.get()), false);
#endif
    shown = true;
    control->getSettings()->setSidePanelVisible(true);
    updatePanedPosition();
}

void SidePanelHost::unpack() {
    if (pendingAllocHandler != 0) {
        g_signal_handler_disconnect(paned.get(), pendingAllocHandler);
        pendingAllocHandler = 0;
    }
    // Never just hide a child of a GtkPaned (dead touch region, see class documentation)
#if GTK_MAJOR_VERSION == 3
    gtk_container_remove(GTK_CONTAINER(paned.get()), hostBox.get());
#else
    gtk_paned_set_end_child(GTK_PANED(paned.get()), nullptr);
#endif
    shown = false;
    control->getSettings()->setSidePanelVisible(false);
}

static int dividerPosition(int panedWidth, int panelWidth) {
    panelWidth = std::min(panelWidth, panedWidth - MIN_PAGE_AREA_WIDTH);
    return std::max(panedWidth - std::max(panelWidth, Settings::MIN_SIDE_PANEL_WIDTH), 0);
}

void SidePanelHost::updatePanedPosition() {
    int width = gtk_widget_get_width(paned.get());
    if (width > 1) {
        gtk_paned_set_position(GTK_PANED(paned.get()),
                               dividerPosition(width, control->getSettings()->getSidePanelWidth()));
        return;
    }

    // The window is not allocated yet (dock shown at startup): wait for the first allocation
    if (pendingAllocHandler == 0) {
        pendingAllocHandler = g_signal_connect(
                paned.get(), "size-allocate", G_CALLBACK(+[](GtkWidget* w, GtkAllocation* alloc, gpointer d) {
                    auto* self = static_cast<SidePanelHost*>(d);
                    g_signal_handler_disconnect(w, self->pendingAllocHandler);
                    self->pendingAllocHandler = 0;
                    gtk_paned_set_position(
                            GTK_PANED(w),
                            dividerPosition(alloc->width, self->control->getSettings()->getSidePanelWidth()));
                }),
                this);
    }
}

void SidePanelHost::saveSize() {
    if (!shown || pendingAllocHandler != 0) {
        return;
    }
    int width = gtk_widget_get_width(hostBox.get());
    if (width > 1) {
        control->getSettings()->setSidePanelWidth(width);
    }
}

void SidePanelHost::updateHeader() {
    gtk_widget_set_visible(switcher, panels.size() > 1);
    gtk_label_set_text(titleLabel, activePanel ? activePanel->getTitle().c_str() : "");
}

void SidePanelHost::onVisibleChildChanged() {
    if (switching) {
        return;
    }
    // The user picked another panel with the stack switcher
    GtkWidget* child = gtk_stack_get_visible_child(stack);
    auto it = std::find_if(panels.begin(), panels.end(), [child](const auto& p) { return p->getWidget() == child; });
    if (it == panels.end() || it->get() == activePanel) {
        return;
    }
    showPanel((*it)->getId());
}

void SidePanelHost::restoreFromSettings() {
    Settings* settings = control->getSettings();
    if (!settings->isSidePanelVisible() || panels.empty()) {
        return;
    }
    std::string_view id = settings->getSidePanelActive();
    if (!getPanel(id)) {
        id = panels.front()->getId();
    }
    showPanel(id);
}
