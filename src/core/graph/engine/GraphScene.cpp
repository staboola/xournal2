#include "GraphScene.h"

#include <algorithm>  // for find_if, min, max, clamp
#include <array>      // for array
#include <cmath>      // for isfinite
#include <limits>     // for numeric_limits
#include <utility>    // for move

#include "AxisTicks.h"        // for formatNumber
#include "ExplicitSampler.h"  // for sampleExplicit
#include "MarchingSquares.h"  // for traceImplicit

namespace xoj::graph {

uint32_t GraphScene::defaultColor(size_t n) {
    static constexpr std::array<uint32_t, 6> PALETTE{0xc74440, 0x2d70b3, 0x388c46, 0x6042a6, 0xfa7e19, 0x000000};
    return PALETTE[n % PALETTE.size()];
}

size_t GraphScene::addItem(std::string text) { return addItem(std::move(text), defaultColor(colorCounter)); }

size_t GraphScene::addItem(std::string text, uint32_t rgb) {
    colorCounter++;
    GraphItem item;
    item.text = std::move(text);
    item.rgb = rgb;
    items.push_back(std::move(item));
    rebuild();
    return items.size() - 1;
}

void GraphScene::removeItem(size_t index) {
    if (index >= items.size()) {
        return;
    }
    items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
    rebuild();
}

void GraphScene::setItemText(size_t index, std::string text) {
    items.at(index).text = std::move(text);
    rebuild();
}

void GraphScene::setItemColor(size_t index, uint32_t rgb) { items.at(index).rgb = rgb; }

void GraphScene::setItemVisible(size_t index, bool visible) { items.at(index).visible = visible; }

const Parameter* GraphScene::findParameter(std::string_view name) const {
    auto it = std::find_if(params.begin(), params.end(), [&](const Parameter& p) { return p.name == name; });
    return it == params.end() ? nullptr : &*it;
}

bool GraphScene::setParameterValue(std::string_view name, double value) {
    auto it = std::find_if(params.begin(), params.end(), [&](const Parameter& p) { return p.name == name; });
    if (it == params.end() || !it->hasSlider() || !std::isfinite(value)) {
        return false;
    }
    if (it->source == Parameter::Source::Slider && it->item) {
        // Keep the text in sync with the slider; rebuild() reads the value back from it
        Parameter& r = remembered[it->name];
        r = *it;
        items[*it->item].text = it->name + " = " + formatNumber(value);
        rebuild();
        return true;
    }
    it->value = value;
    remembered[it->name] = *it;
    if (auto slot = symbols.find(name)) {
        values[*slot] = value;
    }
    return true;
}

bool GraphScene::setParameterRange(std::string_view name, double min, double max, double step) {
    auto it = std::find_if(params.begin(), params.end(), [&](const Parameter& p) { return p.name == name; });
    if (it == params.end() || !it->hasSlider() || !(max > min) || !(step > 0)) {
        return false;
    }
    it->min = min;
    it->max = max;
    it->step = step;
    remembered[it->name] = *it;
    double clamped = std::clamp(it->value, min, max);
    if (clamped != it->value) {
        setParameterValue(name, clamped);
    }
    return true;
}

void GraphScene::rebuild() {
    for (const auto& p: params) {
        remembered[p.name] = p;
    }
    params.clear();

    // Parse. Known names are passed for the splitting of identifiers.
    SymbolTable parseSymbols;
    for (const auto& [name, p]: remembered) {
        parseSymbols.add(name);
    }
    for (auto& item: items) {
        item.eq = Equation::parse(item.text, parseSymbols);
        item.error = item.eq.error;
        item.program = Program();
    }

    auto addParam = [&](const std::string& name, Parameter::Source source, std::optional<size_t> item) -> Parameter& {
        Parameter p;
        if (auto it = remembered.find(name); it != remembered.end()) {
            p = it->second;
        }
        p.name = name;
        p.source = source;
        p.item = item;
        params.push_back(p);
        return params.back();
    };

    // Definitions
    for (size_t i = 0; i < items.size(); i++) {
        auto& item = items[i];
        if (item.eq.kind != Equation::Kind::ParamDef) {
            continue;
        }
        if (findParameter(item.eq.paramName)) {
            item.error = ParseError{ParseErrorCode::DuplicateDefinition, 0, item.text.size(), item.eq.paramName};
            continue;
        }
        if (item.eq.isSliderDefinition()) {
            Parameter& p = addParam(item.eq.paramName, Parameter::Source::Slider, i);
            p.value = item.eq.expr->evalConstant();
            if (std::isfinite(p.value)) {
                // The default range [-10, 10], widened to include the value
                p.min = std::min(p.min, p.value);
                p.max = std::max(p.max, p.value);
            }
        } else {
            addParam(item.eq.paramName, Parameter::Source::Derived, i);
        }
    }

    // Undefined names get a parameter with the value 1
    for (auto& item: items) {
        if (item.error) {
            continue;
        }
        for (const auto& name: item.eq.freeNames) {
            if (!findParameter(name)) {
                Parameter& p = addParam(name, Parameter::Source::Auto, std::nullopt);
                if (!remembered.count(name)) {
                    p.value = 1;
                }
            }
        }
    }

    symbols = SymbolTable();
    for (const auto& p: params) {
        symbols.add(p.name);
    }
    values.assign(symbols.size(), 0.0);
    for (const auto& p: params) {
        values[*symbols.find(p.name)] = p.value;
    }

    for (auto& item: items) {
        if (!item.error && item.eq.expr) {
            item.program = Program::compile(*item.eq.expr, symbols);
        }
    }

    // Derived parameters, in dependency order
    std::vector<bool> resolved(params.size(), true);
    for (size_t k = 0; k < params.size(); k++) {
        resolved[k] = params[k].source != Parameter::Source::Derived;
    }
    bool progress = true;
    while (progress) {
        progress = false;
        for (size_t k = 0; k < params.size(); k++) {
            if (resolved[k]) {
                continue;
            }
            const auto& item = items[*params[k].item];
            bool ready = std::all_of(item.eq.freeNames.begin(), item.eq.freeNames.end(), [&](const std::string& n) {
                auto it = std::find_if(params.begin(), params.end(), [&](const Parameter& p) { return p.name == n; });
                return it != params.end() && resolved[static_cast<size_t>(it - params.begin())];
            });
            if (ready) {
                params[k].value = item.program.eval(values);
                values[*symbols.find(params[k].name)] = params[k].value;
                resolved[k] = true;
                progress = true;
            }
        }
    }
    for (size_t k = 0; k < params.size(); k++) {
        if (!resolved[k]) {
            auto& item = items[*params[k].item];
            item.error = ParseError{ParseErrorCode::CircularDefinition, 0, item.text.size(), params[k].name};
            params[k].value = std::numeric_limits<double>::quiet_NaN();
            values[*symbols.find(params[k].name)] = params[k].value;
        }
    }
}

Geometry GraphScene::compute(const Viewport& vp, const Quality& quality) const {
    Geometry geometry;
    geometry.items.resize(items.size());
    if (!vp.isValid()) {
        return geometry;
    }
    std::vector<double> vars = values;
    for (size_t i = 0; i < items.size(); i++) {
        const auto& item = items[i];
        auto& out = geometry.items[i];
        out.rgb = item.rgb;
        out.error = item.error;
        if (!item.visible || item.error || !item.program.isValid()) {
            continue;
        }
        switch (item.eq.kind) {
            case Equation::Kind::ExplicitY:
                out.lines = sampleExplicit(item.program, SymbolTable::X, vars, vp.xMin, vp.xMax, vp, SampleAxis::X,
                                           SamplerOptions{quality.tolPx});
                break;
            case Equation::Kind::ExplicitX:
                out.lines = sampleExplicit(item.program, SymbolTable::Y, vars, vp.yMin, vp.yMax, vp, SampleAxis::Y,
                                           SamplerOptions{quality.tolPx});
                break;
            case Equation::Kind::Implicit:
                out.lines =
                        traceImplicit(item.program, vars, vp, ImplicitOptions{quality.cellPx, quality.refineLevels});
                break;
            default:
                break;
        }
    }
    return geometry;
}

}  // namespace xoj::graph
