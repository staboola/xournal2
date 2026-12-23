#include "GraphParameterRow.h"

#include <algorithm>  // for min
#include <cmath>      // for isfinite, round

#include "graph/engine/AxisTicks.h"   // for formatNumber
#include "graph/engine/GraphScene.h"  // for Parameter
#include "util/gtk4_helper.h"         // for gtk_box_append
#include "util/i18n.h"                // for _

#include "GraphPanel.h"  // for GraphPanel

namespace xoj::graph::gui {

/// Parses a number typed by the user; '.' is the decimal separator whatever the locale
static bool parseNumber(GtkEntry* entry, double& out) {
    const char* text = gtk_editable_get_text(GTK_EDITABLE(entry));
    char* end = nullptr;
    double v = g_ascii_strtod(text, &end);
    while (end && g_ascii_isspace(*end)) {
        end++;
    }
    if (end == text || (end && *end != '\0') || !std::isfinite(v)) {
        return false;
    }
    out = v;
    return true;
}

static GtkEntry* makeNumberEntry(int chars, const char* tooltip) {
    GtkEntry* e = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_width_chars(e, chars);
#if GTK_MAJOR_VERSION == 3
    gtk_entry_set_input_purpose(e, GTK_INPUT_PURPOSE_NUMBER);
#endif
    gtk_widget_set_tooltip_text(GTK_WIDGET(e), tooltip);
    gtk_widget_set_valign(GTK_WIDGET(e), GTK_ALIGN_CENTER);
    return e;
}

GraphParameterRow::GraphParameterRow(GraphPanel* panel, const Parameter& param): panel(panel), name(param.name) {
    row.reset(gtk_list_box_row_new(), xoj::util::adopt);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row.get()), false);
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row.get()), false);

    GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start(vbox, 6);
    gtk_widget_set_margin_end(vbox, 4);
    gtk_widget_set_margin_top(vbox, 2);
    gtk_widget_set_margin_bottom(vbox, 2);

    GtkWidget* line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget* label = gtk_label_new((name + " =").c_str());
    gtk_widget_add_css_class(label, "monospace");
    gtk_box_append(GTK_BOX(line), label);

    valueEntry = makeNumberEntry(6, _("Value"));
    g_signal_connect(valueEntry, "activate",
                     G_CALLBACK(+[](GtkEntry*, gpointer d) { static_cast<GraphParameterRow*>(d)->onValueEntered(); }),
                     this);
    gtk_box_append(GTK_BOX(line), GTK_WIDGET(valueEntry));

    scale = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, param.min, param.max, param.step));
    gtk_scale_set_draw_value(scale, false);
    gtk_range_set_round_digits(GTK_RANGE(scale), -1);
    gtk_widget_set_hexpand(GTK_WIDGET(scale), true);
    g_signal_connect(scale, "value-changed", G_CALLBACK(+[](GtkRange* r, gpointer d) {
                         auto* self = static_cast<GraphParameterRow*>(d);
                         if (self->updating) {
                             return;
                         }
                         double v = gtk_range_get_value(r);
                         // Snap to the step, so that the text of "a = ..." stays short
                         GtkAdjustment* adj = gtk_range_get_adjustment(r);
                         double min = gtk_adjustment_get_lower(adj);
                         double step = gtk_adjustment_get_step_increment(adj);
                         if (step > 0) {
                             v = std::min(min + std::round((v - min) / step) * step, gtk_adjustment_get_upper(adj));
                         }
                         self->updating = true;
                         gtk_editable_set_text(GTK_EDITABLE(self->valueEntry), formatNumber(v).c_str());
                         self->updating = false;
                         self->panel->onParameterValueChanged(self->name, v);
                     }),
                     this);
    gtk_box_append(GTK_BOX(line), GTK_WIDGET(scale));
    gtk_box_append(GTK_BOX(vbox), line);

    // Range: min <= name <= max, step
    GtkWidget* expander = gtk_expander_new(_("Range"));
    GtkWidget* range = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    minEntry = makeNumberEntry(5, _("Minimum"));
    maxEntry = makeNumberEntry(5, _("Maximum"));
    stepEntry = makeNumberEntry(5, _("Step"));
    gtk_box_append(GTK_BOX(range), GTK_WIDGET(minEntry));
    gtk_box_append(GTK_BOX(range), gtk_label_new((std::string("≤ ") + name + " ≤").c_str()));
    gtk_box_append(GTK_BOX(range), GTK_WIDGET(maxEntry));
    gtk_box_append(GTK_BOX(range), gtk_label_new(_("step")));
    gtk_box_append(GTK_BOX(range), GTK_WIDGET(stepEntry));
    for (GtkEntry* e: {minEntry, maxEntry, stepEntry}) {
        g_signal_connect(
                e, "activate",
                G_CALLBACK(+[](GtkEntry*, gpointer d) { static_cast<GraphParameterRow*>(d)->onRangeEntered(); }), this);
#if GTK_MAJOR_VERSION == 3
        g_signal_connect(e, "focus-out-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer d) -> gboolean {
                             static_cast<GraphParameterRow*>(d)->onRangeEntered();
                             return false;
                         }),
                         this);
#endif
    }
#if GTK_MAJOR_VERSION == 3
    gtk_container_add(GTK_CONTAINER(expander), range);
#else
    gtk_expander_set_child(GTK_EXPANDER(expander), range);
#endif
    gtk_box_append(GTK_BOX(vbox), expander);

    if (param.source == Parameter::Source::Auto) {
        gtk_widget_set_tooltip_text(label, _("Created automatically because the name is used but not defined"));
    }

    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row.get()), vbox);
    update(param);
#if GTK_MAJOR_VERSION == 3
    gtk_widget_show_all(row.get());
#endif
}

GraphParameterRow::~GraphParameterRow() {
    for (GtkEntry* e: {valueEntry, minEntry, maxEntry, stepEntry}) {
        g_signal_handlers_disconnect_by_data(e, this);
    }
    g_signal_handlers_disconnect_by_data(scale, this);
}

void GraphParameterRow::update(const Parameter& param) {
    updating = true;
    GtkAdjustment* adj = gtk_range_get_adjustment(GTK_RANGE(scale));
    gtk_adjustment_configure(adj, param.value, param.min, param.max, param.step, param.step * 10, 0);
    gtk_range_set_increments(GTK_RANGE(scale), param.step, param.step * 10);
    auto setIfNotFocused = [](GtkEntry* e, double v) {
        if (!gtk_widget_has_focus(GTK_WIDGET(e))) {
            gtk_editable_set_text(GTK_EDITABLE(e), formatNumber(v).c_str());
        }
    };
    setIfNotFocused(valueEntry, param.value);
    setIfNotFocused(minEntry, param.min);
    setIfNotFocused(maxEntry, param.max);
    setIfNotFocused(stepEntry, param.step);
    updating = false;
}

void GraphParameterRow::onValueEntered() {
    double v = 0;
    if (parseNumber(valueEntry, v)) {
        panel->onParameterValueChanged(name, v);
    }
}

void GraphParameterRow::onRangeEntered() {
    if (updating) {
        return;
    }
    double min = 0;
    double max = 0;
    double step = 0;
    if (parseNumber(minEntry, min) && parseNumber(maxEntry, max) && parseNumber(stepEntry, step) && max > min &&
        step > 0) {
        panel->onParameterRangeChanged(name, min, max, step);
    }
}

}  // namespace xoj::graph::gui
