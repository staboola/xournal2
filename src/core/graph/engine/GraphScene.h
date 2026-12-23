/*
 * Xournal++
 *
 * The model of the graph pane: expressions, parameters and the computed curves
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <cstddef>      // for size_t
#include <cstdint>      // for uint32_t
#include <map>          // for map
#include <optional>     // for optional
#include <string>       // for string
#include <string_view>  // for string_view
#include <vector>       // for vector

#include "Equation.h"     // for Equation
#include "ParseError.h"   // for ParseError
#include "Polyline.h"     // for Polyline
#include "Program.h"      // for Program
#include "SymbolTable.h"  // for SymbolTable
#include "Viewport.h"     // for Viewport

namespace xoj::graph {

/// One line of the expression list
struct GraphItem {
    std::string text;
    uint32_t rgb = 0;  ///< 0xRRGGBB
    bool visible = true;
    Equation eq;
    Program program;
    /// The parse error, or an error of the scene (duplicate or circular definition)
    std::optional<ParseError> error;
};

struct Parameter {
    enum class Source {
        Slider,   ///< Defined by "a = 2"
        Derived,  ///< Defined by "b = 2a" (no slider)
        Auto,     ///< Used but not defined: created automatically with the value 1
    };

    std::string name;
    double value = 1;
    double min = -10;
    double max = 10;
    double step = 0.1;
    Source source = Source::Auto;
    std::optional<size_t> item;  ///< The defining item (Slider, Derived)

    bool hasSlider() const { return source != Source::Derived; }
};

/// Resolution of the computed curves
struct Quality {
    double tolPx;      ///< Explicit curves: chord tolerance in pixels
    int cellPx;        ///< Implicit curves: base cell size in pixels
    int refineLevels;  ///< Implicit curves: refinement levels

    static constexpr Quality screen() { return {0.3, 6, 2}; }
    /// For export with 1 pixel = 1 point: fine cells of 1 pt so that circles stay round in print
    static constexpr Quality page() { return {0.1, 4, 2}; }
};

struct ItemGeometry {
    uint32_t rgb = 0;
    std::vector<Polyline> lines;  ///< In plane coordinates
    std::optional<ParseError> error;
};

struct Geometry {
    std::vector<ItemGeometry> items;  ///< One per item, in the same order
};

class GraphScene {
public:
    GraphScene() = default;

    /// Adds an item with the next default colour; returns its index
    size_t addItem(std::string text = {});
    size_t addItem(std::string text, uint32_t rgb);
    void removeItem(size_t index);

    /// Re-parses, creates or removes parameters and re-resolves the items that depend on them
    void setItemText(size_t index, std::string text);
    void setItemColor(size_t index, uint32_t rgb);
    void setItemVisible(size_t index, bool visible);

    const std::vector<GraphItem>& getItems() const { return items; }
    const GraphItem& getItem(size_t index) const { return items.at(index); }

    /// Defined parameters (in item order), then automatically created ones (in order of first use)
    const std::vector<Parameter>& getParameters() const { return params; }
    const Parameter* findParameter(std::string_view name) const;

    /**
     * Sets the value of a parameter with a slider. For a parameter defined by an item ("a = 2") the text of that item
     * is rewritten. Returns false if there is no such parameter or it is derived.
     */
    bool setParameterValue(std::string_view name, double value);

    /// Sets the slider range; the value is clamped into it. Returns false for unknown or derived parameters.
    bool setParameterRange(std::string_view name, double min, double max, double step);

    /// Computes all visible curves for `vp`. Pure: can run on another thread while the scene is not modified.
    Geometry compute(const Viewport& vp, const Quality& quality = Quality::screen()) const;

    /// The colour for the n-th item (cycles through a palette that reads well on white paper)
    static uint32_t defaultColor(size_t n);

    Viewport viewport;
    bool showGrid = true;
    bool showAxes = true;

private:
    void rebuild();

    std::vector<GraphItem> items;
    std::vector<Parameter> params;
    /// Values and ranges of parameters that existed before, so that retyping keeps them
    std::map<std::string, Parameter, std::less<>> remembered;
    SymbolTable symbols;
    std::vector<double> values;
    size_t colorCounter = 0;
};

}  // namespace xoj::graph
