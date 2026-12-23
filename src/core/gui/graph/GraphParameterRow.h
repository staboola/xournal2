/*
 * Xournal++
 *
 * A slider for one parameter of the graph panel
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string

#include <gtk/gtk.h>  // for GtkWidget, GtkScale, GtkEntry

#include "util/raii/GObjectSPtr.h"  // for WidgetSPtr

namespace xoj::graph {
struct Parameter;
}

namespace xoj::graph::gui {

class GraphPanel;

/// name = [value] [------o------], with min / max / step in an expander
class GraphParameterRow {
public:
    GraphParameterRow(GraphPanel* panel, const Parameter& param);
    ~GraphParameterRow();

    GraphParameterRow(const GraphParameterRow&) = delete;
    GraphParameterRow& operator=(const GraphParameterRow&) = delete;

    GtkWidget* getWidget() const { return row.get(); }
    const std::string& getName() const { return name; }

    /// Updates the widgets without notifying the panel
    void update(const Parameter& param);

private:
    void onValueEntered();
    void onRangeEntered();

    GraphPanel* panel;
    std::string name;
    xoj::util::WidgetSPtr row;
    GtkScale* scale = nullptr;
    GtkEntry* valueEntry = nullptr;
    GtkEntry* minEntry = nullptr;
    GtkEntry* maxEntry = nullptr;
    GtkEntry* stepEntry = nullptr;
    bool updating = false;
};

}  // namespace xoj::graph::gui
