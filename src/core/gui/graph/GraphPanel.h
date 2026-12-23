/*
 * Xournal++
 *
 * The graph panel: a list of expressions, sliders for parameters and a live plot
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstdint>      // for uint32_t
#include <memory>       // for unique_ptr
#include <string>       // for string
#include <string_view>  // for string_view
#include <vector>       // for vector

#include <gtk/gtk.h>  // for GtkWidget

#include "graph/engine/GraphExport.h"  // for ExportOptions
#include "graph/engine/GraphScene.h"   // for GraphScene
#include "gui/sidepanel/SidePanel.h"   // for SidePanel
#include "util/raii/GObjectSPtr.h"     // for WidgetSPtr

class Control;

namespace xoj::graph::gui {

class GraphCanvas;
class GraphExpressionRow;
class GraphParameterRow;

class GraphPanel: public SidePanel {
public:
    static constexpr std::string_view ID = "graph";

    explicit GraphPanel(Control* control);
    ~GraphPanel() override;

    std::string_view getId() const override { return ID; }
    std::string getTitle() const override;
    const char* getIconName() const override;
    GtkWidget* getWidget() const override { return root.get(); }
    void onShown() override;

    const GraphScene& getScene() const { return scene; }

    /// Appends an empty expression (or `text`) and focuses it
    void addExpression(const std::string& text = {});

    // Called by the rows
    void onExpressionChanged(GraphExpressionRow* row);
    void onExpressionActivated(GraphExpressionRow* row);
    void onExpressionDeleted(GraphExpressionRow* row);
    void onExpressionVisibilityChanged(GraphExpressionRow* row, bool visible);
    void onExpressionColorChanged(GraphExpressionRow* row, uint32_t rgb);
    void onParameterValueChanged(const std::string& name, double value);
    void onParameterRangeChanged(const std::string& name, double min, double max, double step);

    /// Inserts the visible part of the graph into the current page, as strokes and text or as an image
    void insertIntoPage(bool asImage = false);

private:
    void buildInsertBar();
    xoj::graph::ExportOptions exportOptions() const;

    size_t indexOf(const GraphExpressionRow* row) const;
    /// Updates errors, texts and parameter rows from the scene, then redraws
    void syncFromScene();
    /// The colours offered for curves: the Xournal++ palette, so that curves match the pens
    std::vector<uint32_t> curveColors() const;

    Control* control;
    GraphScene scene;
    std::unique_ptr<GraphCanvas> canvas;

    xoj::util::WidgetSPtr root;
    GtkListBox* expressionList = nullptr;
    GtkListBox* parameterList = nullptr;
    GtkWidget* parameterLabel = nullptr;
    GtkWidget* equalButton = nullptr;
    GtkWidget* gridButton = nullptr;
    GtkWidget* bottomBar = nullptr;

    std::vector<std::unique_ptr<GraphExpressionRow>> rows;
    std::vector<std::unique_ptr<GraphParameterRow>> paramRows;

    // Insert preferences (kept while the application runs)
    bool insertGrid = false;
    bool insertLabels = true;
    double insertWidthPt = 240;
};

}  // namespace xoj::graph::gui
