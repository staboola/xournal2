/*
 * Xournal++
 *
 * One line of the expression list of the graph panel
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstdint>  // for uint32_t
#include <string>   // for string
#include <vector>   // for vector

#include <gtk/gtk.h>  // for GtkWidget, GtkEntry

#include "util/raii/GObjectSPtr.h"  // for WidgetSPtr

namespace xoj::graph::gui {

class GraphPanel;

/// [colour swatch | entry | visibility toggle | delete], in a GtkListBoxRow
class GraphExpressionRow {
public:
    /// `palette`: the colours offered by the swatch (0xRRGGBB)
    GraphExpressionRow(GraphPanel* panel, const std::string& text, uint32_t rgb, std::vector<uint32_t> palette);
    ~GraphExpressionRow();

    GraphExpressionRow(const GraphExpressionRow&) = delete;
    GraphExpressionRow& operator=(const GraphExpressionRow&) = delete;

    GtkWidget* getWidget() const { return row.get(); }
    GtkEntry* getEntry() const { return entry; }

    /// Sets the text without notifying the panel (e.g. after a slider rewrote "a = 2")
    void setText(const std::string& text);
    std::string getText() const;

    /// Shows a warning icon with `message` as tooltip, or no icon if `message` is empty
    void setError(const std::string& message);
    void setColor(uint32_t rgb);
    uint32_t getColor() const { return rgb; }
    void grabFocus();

private:
    void showColorPopover();

    GraphPanel* panel;
    xoj::util::WidgetSPtr row;
    GtkEntry* entry = nullptr;
    GtkWidget* colorButton = nullptr;
    GtkWidget* swatch = nullptr;
    GtkWidget* visibleButton = nullptr;
    GtkWidget* deleteButton = nullptr;
    xoj::util::WidgetSPtr popover;  ///< Created on first use
    uint32_t rgb;
    std::vector<uint32_t> palette;
    bool updating = false;
};

}  // namespace xoj::graph::gui
