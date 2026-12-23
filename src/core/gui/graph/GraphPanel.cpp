#include "GraphPanel.h"

#include <algorithm>  // for clamp, find_if, max
#include <cmath>      // for lround
#include <utility>    // for move

#include "control/Control.h"                        // for Control
#include "control/graph/GraphInsertController.h"    // for GraphInsertController
#include "graph/engine/Equation.h"                  // for Equation
#include "gui/toolbarMenubar/model/ColorPalette.h"  // for Palette
#include "util/NamedColor.h"                        // for NamedColor
#include "util/gtk4_helper.h"                       // for gtk_box_append
#include "util/i18n.h"                              // for _

#include "GraphCanvas.h"         // for GraphCanvas
#include "GraphErrorMessages.h"  // for toMessage
#include "GraphExpressionRow.h"  // for GraphExpressionRow
#include "GraphParameterRow.h"   // for GraphParameterRow

namespace xoj::graph::gui {

/// Zoom factor of the zoom buttons
constexpr double BUTTON_ZOOM = 1.5;

static GtkWidget* makeToolButton(const char* icon, const char* tooltip, bool toggle = false) {
    GtkWidget* b = toggle ? gtk_toggle_button_new() : gtk_button_new();
#if GTK_MAJOR_VERSION == 3
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_button_set_image(GTK_BUTTON(b), gtk_image_new_from_icon_name(icon, GTK_ICON_SIZE_SMALL_TOOLBAR));
#else
    gtk_button_set_has_frame(GTK_BUTTON(b), false);
    gtk_button_set_icon_name(GTK_BUTTON(b), icon);
#endif
    gtk_widget_set_tooltip_text(b, tooltip);
    return b;
}

GraphPanel::GraphPanel(Control* control): control(control) {
    root.reset(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), xoj::util::adopt);

    // 1. View buttons
    GtkWidget* tools = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_margin_start(tools, 2);
    gtk_widget_set_margin_end(tools, 2);

    GtkWidget* addButton = makeToolButton("list-add-symbolic", _("Add expression"));
    g_signal_connect(addButton, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer self) { static_cast<GraphPanel*>(self)->addExpression(); }),
                     this);
    gtk_box_append(GTK_BOX(tools), addButton);
    gtk_box_append(GTK_BOX(tools), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

    GtkWidget* zoomIn = makeToolButton("zoom-in-symbolic", _("Zoom in"));
    g_signal_connect(zoomIn, "clicked", G_CALLBACK(+[](GtkButton*, gpointer self) {
                         static_cast<GraphPanel*>(self)->canvas->zoom(BUTTON_ZOOM);
                     }),
                     this);
    gtk_box_append(GTK_BOX(tools), zoomIn);

    GtkWidget* zoomOut = makeToolButton("zoom-out-symbolic", _("Zoom out"));
    g_signal_connect(zoomOut, "clicked", G_CALLBACK(+[](GtkButton*, gpointer self) {
                         static_cast<GraphPanel*>(self)->canvas->zoom(1 / BUTTON_ZOOM);
                     }),
                     this);
    gtk_box_append(GTK_BOX(tools), zoomOut);

    GtkWidget* reset = makeToolButton("zoom-original-symbolic", _("Reset view (-10 to 10)"));
    g_signal_connect(
            reset, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer self) { static_cast<GraphPanel*>(self)->canvas->resetView(); }), this);
    gtk_box_append(GTK_BOX(tools), reset);
    gtk_box_append(GTK_BOX(tools), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

    equalButton = gtk_toggle_button_new_with_label("1:1");
#if GTK_MAJOR_VERSION == 3
    gtk_button_set_relief(GTK_BUTTON(equalButton), GTK_RELIEF_NONE);
#endif
    gtk_widget_set_tooltip_text(equalButton, _("Equal units on both axes (circles look round)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(equalButton), true);
    g_signal_connect(equalButton, "toggled", G_CALLBACK(+[](GtkToggleButton* b, gpointer self) {
                         static_cast<GraphPanel*>(self)->canvas->setEqualAspect(gtk_toggle_button_get_active(b));
                     }),
                     this);
    gtk_box_append(GTK_BOX(tools), equalButton);

    gridButton = makeToolButton("view-grid-symbolic", _("Show grid"), true);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(gridButton), scene.showGrid);
    g_signal_connect(gridButton, "toggled", G_CALLBACK(+[](GtkToggleButton* b, gpointer d) {
                         auto* self = static_cast<GraphPanel*>(d);
                         self->scene.showGrid = gtk_toggle_button_get_active(b);
                         self->canvas->invalidate();
                     }),
                     this);
    gtk_box_append(GTK_BOX(tools), gridButton);
    gtk_box_append(GTK_BOX(root.get()), tools);

    // 2. Expressions and parameters above 3. the canvas, with an adjustable split
    GtkWidget* split = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_vexpand(split, true);

    GtkWidget* listBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    expressionList = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_selection_mode(expressionList, GTK_SELECTION_NONE);
    gtk_box_append(GTK_BOX(listBox), GTK_WIDGET(expressionList));

    parameterLabel = gtk_label_new(_("Parameters"));
    gtk_label_set_xalign(GTK_LABEL(parameterLabel), 0);
    gtk_widget_set_margin_start(parameterLabel, 6);
    gtk_widget_set_margin_top(parameterLabel, 6);
    gtk_widget_add_css_class(parameterLabel, "dim-label");
    gtk_box_append(GTK_BOX(listBox), parameterLabel);

    parameterList = GTK_LIST_BOX(gtk_list_box_new());
    gtk_list_box_set_selection_mode(parameterList, GTK_SELECTION_NONE);
    gtk_box_append(GTK_BOX(listBox), GTK_WIDGET(parameterList));

    GtkWidget* scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), listBox);
    gtk_widget_set_size_request(scroll, -1, 120);

    canvas = std::make_unique<GraphCanvas>(scene);

#if GTK_MAJOR_VERSION == 3
    gtk_paned_pack1(GTK_PANED(split), scroll, false, false);
    gtk_paned_pack2(GTK_PANED(split), canvas->getWidget(), true, false);
#else
    gtk_paned_set_start_child(GTK_PANED(split), scroll);
    gtk_paned_set_resize_start_child(GTK_PANED(split), false);
    gtk_paned_set_shrink_start_child(GTK_PANED(split), false);
    gtk_paned_set_end_child(GTK_PANED(split), canvas->getWidget());
    gtk_paned_set_shrink_end_child(GTK_PANED(split), false);
#endif
    // About 40 % of the height for the list (of a typical 900 px window)
    gtk_paned_set_position(GTK_PANED(split), 260);
    gtk_box_append(GTK_BOX(root.get()), split);

    // 4. Bottom bar
    bottomBar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_margin_start(bottomBar, 4);
    gtk_widget_set_margin_end(bottomBar, 4);
    gtk_widget_set_margin_top(bottomBar, 4);
    gtk_widget_set_margin_bottom(bottomBar, 4);
    gtk_box_append(GTK_BOX(root.get()), bottomBar);
    buildInsertBar();

    addExpression();
#if GTK_MAJOR_VERSION == 3
    gtk_widget_show_all(root.get());
#endif
    syncFromScene();
}

GraphPanel::~GraphPanel() {
    // Rows first: they disconnect from their widgets, which are still alive
    paramRows.clear();
    rows.clear();
    canvas.reset();
}

auto GraphPanel::getTitle() const -> std::string { return _("Graph"); }

auto GraphPanel::getIconName() const -> const char* { return "accessories-calculator-symbolic"; }

void GraphPanel::onShown() {
    if (!rows.empty()) {
        rows.back()->grabFocus();
    }
}

auto GraphPanel::curveColors() const -> std::vector<uint32_t> {
    std::vector<uint32_t> colors;
    const Palette& palette = control->getPalette();
    for (size_t i = 0; i < palette.size(); i++) {
        colors.push_back(uint32_t(palette.getColorAt(i).getColor()) & 0xffffffU);
    }
    if (colors.empty()) {
        for (size_t i = 0; i < 6; i++) {
            colors.push_back(GraphScene::defaultColor(i));
        }
    }
    return colors;
}

void GraphPanel::addExpression(const std::string& text) {
    size_t index = scene.addItem(text);
    auto row = std::make_unique<GraphExpressionRow>(this, text, scene.getItem(index).rgb, curveColors());
    gtk_list_box_append(expressionList, row->getWidget());
    row->grabFocus();
    rows.push_back(std::move(row));
    syncFromScene();
}

auto GraphPanel::indexOf(const GraphExpressionRow* row) const -> size_t {
    auto it = std::find_if(rows.begin(), rows.end(), [row](const auto& r) { return r.get() == row; });
    return static_cast<size_t>(it - rows.begin());
}

void GraphPanel::onExpressionChanged(GraphExpressionRow* row) {
    size_t i = indexOf(row);
    if (i >= rows.size()) {
        return;
    }
    scene.setItemText(i, row->getText());
    syncFromScene();
}

void GraphPanel::onExpressionActivated(GraphExpressionRow* row) {
    size_t i = indexOf(row);
    if (i + 1 < rows.size()) {
        rows[i + 1]->grabFocus();
    } else if (!row->getText().empty()) {
        addExpression();
    }
}

void GraphPanel::onExpressionDeleted(GraphExpressionRow* row) {
    size_t i = indexOf(row);
    if (i >= rows.size()) {
        return;
    }
    scene.removeItem(i);
#if GTK_MAJOR_VERSION == 3
    gtk_container_remove(GTK_CONTAINER(expressionList), row->getWidget());
#else
    gtk_list_box_remove(expressionList, row->getWidget());
#endif
    // Destroys the row whose button emitted the signal: GTK keeps the button alive until the emission ends
    rows.erase(rows.begin() + static_cast<std::ptrdiff_t>(i));
    if (rows.empty()) {
        addExpression();
        return;
    }
    rows[std::min(i, rows.size() - 1)]->grabFocus();
    syncFromScene();
}

void GraphPanel::onExpressionVisibilityChanged(GraphExpressionRow* row, bool visible) {
    size_t i = indexOf(row);
    if (i < rows.size()) {
        scene.setItemVisible(i, visible);
        canvas->invalidate();
    }
}

void GraphPanel::onExpressionColorChanged(GraphExpressionRow* row, uint32_t rgb) {
    size_t i = indexOf(row);
    if (i < rows.size()) {
        scene.setItemColor(i, rgb);
        canvas->invalidate();
    }
}

void GraphPanel::onParameterValueChanged(const std::string& name, double value) {
    if (scene.setParameterValue(name, value)) {
        syncFromScene();
    }
}

void GraphPanel::onParameterRangeChanged(const std::string& name, double min, double max, double step) {
    if (scene.setParameterRange(name, min, max, step)) {
        syncFromScene();
    }
}

void GraphPanel::buildInsertBar() {
    GtkWidget* insert = gtk_button_new_with_label(_("Insert into page"));
    gtk_widget_add_css_class(insert, "suggested-action");
    gtk_widget_set_hexpand(insert, true);
    gtk_widget_set_tooltip_text(insert, _("Insert the visible part of the graph as strokes and text"));
    g_signal_connect(insert, "clicked",
                     G_CALLBACK(+[](GtkButton*, gpointer self) { static_cast<GraphPanel*>(self)->insertIntoPage(); }),
                     this);
    gtk_box_append(GTK_BOX(bottomBar), insert);

    // Options
    GtkWidget* options = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_margin_start(options, 8);
    gtk_widget_set_margin_end(options, 8);
    gtk_widget_set_margin_top(options, 8);
    gtk_widget_set_margin_bottom(options, 8);

    GtkWidget* grid = gtk_check_button_new_with_label(_("Include grid"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(grid), insertGrid);
    g_signal_connect(grid, "toggled", G_CALLBACK(+[](GtkWidget* b, gpointer self) {
                         static_cast<GraphPanel*>(self)->insertGrid = gtk_check_button_get_active(GTK_CHECK_BUTTON(b));
                     }),
                     this);
    gtk_box_append(GTK_BOX(options), grid);

    GtkWidget* labels = gtk_check_button_new_with_label(_("Include axis labels"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(labels), insertLabels);
    g_signal_connect(labels, "toggled", G_CALLBACK(+[](GtkWidget* b, gpointer self) {
                         static_cast<GraphPanel*>(self)->insertLabels =
                                 gtk_check_button_get_active(GTK_CHECK_BUTTON(b));
                     }),
                     this);
    gtk_box_append(GTK_BOX(options), labels);

    gtk_box_append(GTK_BOX(options), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget* sizeLabel = gtk_label_new(_("Size"));
    gtk_label_set_xalign(GTK_LABEL(sizeLabel), 0);
    gtk_box_append(GTK_BOX(options), sizeLabel);

    struct SizeChoice {
        const char* label;
        double widthPt;
    };
    const SizeChoice sizes[] = {{_("Small"), 160}, {_("Medium"), 240}, {_("Large"), 360}};
#if GTK_MAJOR_VERSION == 3
    GSList* group = nullptr;
#else
    GtkWidget* first = nullptr;
#endif
    for (const auto& size: sizes) {
#if GTK_MAJOR_VERSION == 3
        GtkWidget* b = gtk_radio_button_new_with_label(group, size.label);
        group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(b));
#else
        GtkWidget* b = gtk_check_button_new_with_label(size.label);
        if (first) {
            gtk_check_button_set_group(GTK_CHECK_BUTTON(b), GTK_CHECK_BUTTON(first));
        } else {
            first = b;
        }
#endif
        gtk_check_button_set_active(GTK_CHECK_BUTTON(b), size.widthPt == insertWidthPt);
        g_object_set_data(G_OBJECT(b), "xoj-graph-width", GINT_TO_POINTER(static_cast<int>(size.widthPt)));
        g_signal_connect(b, "toggled", G_CALLBACK(+[](GtkWidget* b, gpointer self) {
                             if (gtk_check_button_get_active(GTK_CHECK_BUTTON(b))) {
                                 static_cast<GraphPanel*>(self)->insertWidthPt =
                                         GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "xoj-graph-width"));
                             }
                         }),
                         this);
        gtk_box_append(GTK_BOX(options), b);
    }

    gtk_box_append(GTK_BOX(options), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget* asImage = gtk_button_new_with_label(_("Insert as image"));
    gtk_widget_set_tooltip_text(asImage, _("Insert the graph as one picture instead of strokes"));
    gtk_box_append(GTK_BOX(options), asImage);

    GtkWidget* menuButton = gtk_menu_button_new();
    gtk_widget_set_tooltip_text(menuButton, _("Insert options"));
#if GTK_MAJOR_VERSION == 3
    GtkWidget* popover = gtk_popover_new(menuButton);
    gtk_container_add(GTK_CONTAINER(popover), options);
    gtk_widget_show_all(options);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(menuButton), popover);
#else
    GtkWidget* popover = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(popover), options);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(menuButton), popover);
#endif
    gtk_box_append(GTK_BOX(bottomBar), menuButton);

    g_object_set_data(G_OBJECT(asImage), "xoj-graph-popover", popover);
    g_signal_connect(asImage, "clicked", G_CALLBACK(+[](GtkButton* b, gpointer self) {
                         gtk_popover_popdown(GTK_POPOVER(g_object_get_data(G_OBJECT(b), "xoj-graph-popover")));
                         static_cast<GraphPanel*>(self)->insertIntoPage(true);
                     }),
                     this);
}

auto GraphPanel::exportOptions() const -> ExportOptions {
    ExportOptions options;
    options.widthPt = insertWidthPt;
    // Same aspect as the canvas, so that the page shows what the panel shows
    const auto& vp = scene.viewport;
    double aspect = vp.widthPx > 0 ? static_cast<double>(vp.heightPx) / vp.widthPx : 0.75;
    options.heightPt = insertWidthPt * std::clamp(aspect, 0.25, 2.0);
    options.grid = insertGrid;
    options.labels = insertLabels;
    return options;
}

void GraphPanel::insertIntoPage(bool asImage) {
    ExportOptions options = exportOptions();
    // If the aspect of the box was clamped, show more (or less) of the plane instead of distorting it
    Viewport vp = scene.viewport;
    vp.resize(vp.widthPx, std::max(1, static_cast<int>(std::lround(vp.widthPx * options.heightPt / options.widthPt))));
    if (asImage) {
        GraphInsertController::insertAsImage(control, scene, vp, options);
    } else {
        GraphInsertController::insertAsStrokes(control, scene, vp, options);
    }
}

void GraphPanel::syncFromScene() {
    const auto& items = scene.getItems();
    for (size_t i = 0; i < rows.size() && i < items.size(); i++) {
        const auto& item = items[i];
        // A slider may have rewritten "a = 2"
        rows[i]->setText(item.text);
        bool showError = item.error && item.eq.kind != Equation::Kind::Empty;
        rows[i]->setError(showError ? toMessage(*item.error) : std::string());
    }

    // One row for each parameter with a slider; rebuilt only when the set of names changes
    std::vector<const Parameter*> sliders;
    for (const auto& p: scene.getParameters()) {
        if (p.hasSlider()) {
            sliders.push_back(&p);
        }
    }
    bool same = sliders.size() == paramRows.size();
    for (size_t i = 0; same && i < sliders.size(); i++) {
        same = sliders[i]->name == paramRows[i]->getName();
    }
    if (same) {
        for (size_t i = 0; i < sliders.size(); i++) {
            paramRows[i]->update(*sliders[i]);
        }
    } else {
        for (auto& r: paramRows) {
#if GTK_MAJOR_VERSION == 3
            gtk_container_remove(GTK_CONTAINER(parameterList), r->getWidget());
#else
            gtk_list_box_remove(parameterList, r->getWidget());
#endif
        }
        paramRows.clear();
        for (const Parameter* p: sliders) {
            auto r = std::make_unique<GraphParameterRow>(this, *p);
            gtk_list_box_append(parameterList, r->getWidget());
            paramRows.push_back(std::move(r));
        }
    }
    gtk_widget_set_visible(parameterLabel, !paramRows.empty());
    gtk_widget_set_visible(GTK_WIDGET(parameterList), !paramRows.empty());

    canvas->invalidate();
}

}  // namespace xoj::graph::gui
