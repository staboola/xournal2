#include "GraphExpressionRow.h"

#include <algorithm>  // for min
#include <utility>    // for move

#include <gdk/gdkkeysyms.h>  // for GDK_KEY_z

#include "util/gtk4_helper.h"  // for gtk_box_append, gtk_popover_set_child
#include "util/i18n.h"         // for _

#include "GraphPanel.h"  // for GraphPanel

namespace xoj::graph::gui {

static void setSourceRgb(cairo_t* cr, uint32_t rgb) {
    cairo_set_source_rgb(cr, ((rgb >> 16) & 0xff) / 255.0, ((rgb >> 8) & 0xff) / 255.0, (rgb & 0xff) / 255.0);
}

/// A small square of colour `*rgb` (the pointer must outlive the widget)
static GtkWidget* makeSwatch(const uint32_t* rgb, int size) {
    GtkWidget* area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, size, size);
    gtk_widget_set_valign(area, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(
            GTK_DRAWING_AREA(area),
            +[](GtkDrawingArea*, cairo_t* cr, int w, int h, gpointer data) {
                cairo_arc(cr, w / 2.0, h / 2.0, std::min(w, h) / 2.0 - 1, 0, 2 * G_PI);
                setSourceRgb(cr, *static_cast<const uint32_t*>(data));
                cairo_fill_preserve(cr);
                cairo_set_source_rgba(cr, 0, 0, 0, 0.3);
                cairo_set_line_width(cr, 1);
                cairo_stroke(cr);
            },
            const_cast<uint32_t*>(rgb), nullptr);
    return area;
}

static GtkWidget* makeIconButton(const char* icon, const char* tooltip) {
#if GTK_MAJOR_VERSION == 3
    GtkWidget* b = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
#else
    GtkWidget* b = gtk_button_new_from_icon_name(icon);
    gtk_button_set_has_frame(GTK_BUTTON(b), false);
#endif
    gtk_widget_set_tooltip_text(b, tooltip);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}

GraphExpressionRow::GraphExpressionRow(GraphPanel* panel, const std::string& text, uint32_t rgb,
                                       std::vector<uint32_t> palette):
        panel(panel), rgb(rgb), palette(std::move(palette)) {
    row.reset(gtk_list_box_row_new(), xoj::util::adopt);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row.get()), false);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row.get()), false);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_widget_set_margin_start(box, 4);
    gtk_widget_set_margin_end(box, 2);
    gtk_widget_set_margin_top(box, 2);
    gtk_widget_set_margin_bottom(box, 2);

    colorButton = gtk_button_new();
#if GTK_MAJOR_VERSION == 3
    gtk_button_set_relief(GTK_BUTTON(colorButton), GTK_RELIEF_NONE);
#endif
    gtk_widget_set_tooltip_text(colorButton, _("Colour"));
    swatch = makeSwatch(&this->rgb, 16);
    gtk_button_set_child(GTK_BUTTON(colorButton), swatch);
    gtk_widget_set_valign(colorButton, GTK_ALIGN_CENTER);
    g_signal_connect(colorButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer self) {
                         static_cast<GraphExpressionRow*>(self)->showColorPopover();
                     }),
                     this);
    gtk_box_append(GTK_BOX(box), colorButton);

    entry = GTK_ENTRY(gtk_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(entry), true);
    gtk_entry_set_width_chars(entry, 8);
    gtk_entry_set_placeholder_text(entry, _("e.g. y = x^2 - 4x + 3"));
    gtk_widget_add_css_class(GTK_WIDGET(entry), "monospace");
    gtk_editable_set_text(GTK_EDITABLE(entry), text.c_str());
    g_signal_connect(entry, "changed", G_CALLBACK(+[](GtkEditable*, gpointer d) {
                         auto* self = static_cast<GraphExpressionRow*>(d);
                         if (!self->updating) {
                             self->panel->onExpressionChanged(self);
                         }
                     }),
                     this);
    g_signal_connect(entry, "activate", G_CALLBACK(+[](GtkEntry*, gpointer d) {
                         auto* self = static_cast<GraphExpressionRow*>(d);
                         self->panel->onExpressionActivated(self);
                     }),
                     this);
#if GTK_MAJOR_VERSION == 3
    // GtkEntry has no undo in GTK 3: without this, Ctrl+Z would fall through to the window and undo the document
    g_signal_connect(entry, "key-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventKey* e, gpointer) -> gboolean {
                         if ((e->state & GDK_CONTROL_MASK) && (e->keyval == GDK_KEY_z || e->keyval == GDK_KEY_Z ||
                                                               e->keyval == GDK_KEY_y || e->keyval == GDK_KEY_Y)) {
                             return true;
                         }
                         return false;
                     }),
                     nullptr);
#endif
    gtk_box_append(GTK_BOX(box), GTK_WIDGET(entry));

    visibleButton = gtk_toggle_button_new();
#if GTK_MAJOR_VERSION == 3
    gtk_button_set_relief(GTK_BUTTON(visibleButton), GTK_RELIEF_NONE);
    gtk_button_set_image(GTK_BUTTON(visibleButton),
                         gtk_image_new_from_icon_name("view-reveal-symbolic", GTK_ICON_SIZE_MENU));
#else
    gtk_button_set_icon_name(GTK_BUTTON(visibleButton), "view-reveal-symbolic");
#endif
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(visibleButton), true);
    gtk_widget_set_tooltip_text(visibleButton, _("Show or hide this curve"));
    gtk_widget_set_valign(visibleButton, GTK_ALIGN_CENTER);
    g_signal_connect(visibleButton, "toggled", G_CALLBACK(+[](GtkToggleButton* b, gpointer d) {
                         auto* self = static_cast<GraphExpressionRow*>(d);
                         bool visible = gtk_toggle_button_get_active(b);
#if GTK_MAJOR_VERSION == 3
                         gtk_button_set_image(GTK_BUTTON(b),
                                              gtk_image_new_from_icon_name(
                                                      visible ? "view-reveal-symbolic" : "view-conceal-symbolic",
                                                      GTK_ICON_SIZE_MENU));
#else
                         gtk_button_set_icon_name(GTK_BUTTON(b),
                                                  visible ? "view-reveal-symbolic" : "view-conceal-symbolic");
#endif
                         gtk_widget_set_opacity(self->swatch, visible ? 1.0 : 0.3);
                         self->panel->onExpressionVisibilityChanged(self, visible);
                     }),
                     this);
    gtk_box_append(GTK_BOX(box), visibleButton);

    deleteButton = makeIconButton("edit-delete-symbolic", _("Delete this expression"));
    g_signal_connect(deleteButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer d) {
                         auto* self = static_cast<GraphExpressionRow*>(d);
                         // May destroy this row
                         self->panel->onExpressionDeleted(self);
                     }),
                     this);
    gtk_box_append(GTK_BOX(box), deleteButton);

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row.get()), box);
#if GTK_MAJOR_VERSION == 3
    gtk_widget_show_all(row.get());
#endif
}

GraphExpressionRow::~GraphExpressionRow() {
    g_signal_handlers_disconnect_by_data(colorButton, this);
    g_signal_handlers_disconnect_by_data(entry, this);
    g_signal_handlers_disconnect_by_data(visibleButton, this);
    g_signal_handlers_disconnect_by_data(deleteButton, this);
    // The swatch draws this->rgb: take the row out of the list, so that it is freed with this object
    if (GtkWidget* parent = gtk_widget_get_parent(row.get())) {
#if GTK_MAJOR_VERSION == 3
        gtk_container_remove(GTK_CONTAINER(parent), row.get());
#else
        gtk_list_box_remove(GTK_LIST_BOX(parent), row.get());
#endif
    }
    if (popover) {
#if GTK_MAJOR_VERSION == 3
        gtk_widget_destroy(popover.get());
#else
        gtk_widget_unparent(popover.get());
#endif
    }
}

void GraphExpressionRow::setText(const std::string& text) {
    if (getText() == text) {
        return;
    }
    updating = true;
    int pos = gtk_editable_get_position(GTK_EDITABLE(entry));
    gtk_editable_set_text(GTK_EDITABLE(entry), text.c_str());
    gtk_editable_set_position(GTK_EDITABLE(entry), pos);
    updating = false;
}

auto GraphExpressionRow::getText() const -> std::string { return gtk_editable_get_text(GTK_EDITABLE(entry)); }

void GraphExpressionRow::setError(const std::string& message) {
    if (message.empty()) {
        gtk_entry_set_icon_from_icon_name(entry, GTK_ENTRY_ICON_SECONDARY, nullptr);
        return;
    }
    gtk_entry_set_icon_from_icon_name(entry, GTK_ENTRY_ICON_SECONDARY, "dialog-warning-symbolic");
    gtk_entry_set_icon_tooltip_text(entry, GTK_ENTRY_ICON_SECONDARY, message.c_str());
}

void GraphExpressionRow::setColor(uint32_t color) {
    rgb = color;
    gtk_widget_queue_draw(swatch);
}

void GraphExpressionRow::grabFocus() { gtk_widget_grab_focus(GTK_WIDGET(entry)); }

void GraphExpressionRow::showColorPopover() {
    if (!popover) {
#if GTK_MAJOR_VERSION == 3
        popover.reset(gtk_popover_new(colorButton), xoj::util::refsink);
#else
        popover.reset(gtk_popover_new(), xoj::util::refsink);
        gtk_widget_set_parent(popover.get(), colorButton);
#endif
        GtkWidget* grid = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
        gtk_grid_set_column_spacing(GTK_GRID(grid), 2);
        gtk_widget_set_margin_start(grid, 4);
        gtk_widget_set_margin_end(grid, 4);
        gtk_widget_set_margin_top(grid, 4);
        gtk_widget_set_margin_bottom(grid, 4);
        constexpr int COLUMNS = 6;
        for (size_t i = 0; i < palette.size(); i++) {
            GtkWidget* b = gtk_button_new();
#if GTK_MAJOR_VERSION == 3
            gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
#endif
            gtk_button_set_child(GTK_BUTTON(b), makeSwatch(&palette[i], 20));
            g_object_set_data(G_OBJECT(b), "xoj-graph-color-index", GSIZE_TO_POINTER(i));
            g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton* b, gpointer d) {
                                 auto* self = static_cast<GraphExpressionRow*>(d);
                                 size_t i = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(b), "xoj-graph-color-index"));
                                 self->setColor(self->palette[i]);
                                 gtk_popover_popdown(GTK_POPOVER(self->popover.get()));
                                 self->panel->onExpressionColorChanged(self, self->rgb);
                             }),
                             this);
            gtk_grid_attach(GTK_GRID(grid), b, static_cast<int>(i % COLUMNS), static_cast<int>(i / COLUMNS), 1, 1);
        }
        gtk_popover_set_child(GTK_POPOVER(popover.get()), grid);
#if GTK_MAJOR_VERSION == 3
        gtk_widget_show_all(grid);
#endif
    }
    gtk_popover_popup(GTK_POPOVER(popover.get()));
}

}  // namespace xoj::graph::gui
