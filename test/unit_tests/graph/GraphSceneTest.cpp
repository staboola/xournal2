#include <cmath>

#include <gtest/gtest.h>

#include "graph/engine/GraphScene.h"

using namespace xoj::graph;
using Source = Parameter::Source;

namespace {
const Viewport VP = Viewport::standard(400, 400);

/// y of the first curve of item `i` at the point closest to x
double yAt(const Geometry& g, size_t i, double x) {
    double best = 1e9;
    double y = std::nan("");
    for (const auto& l: g.items.at(i).lines) {
        for (const auto& p: l) {
            if (std::abs(p.x - x) < best) {
                best = std::abs(p.x - x);
                y = p.y;
            }
        }
    }
    return y;
}
}  // namespace

TEST(GraphScene, explicitItem) {
    GraphScene scene;
    size_t i = scene.addItem("y = x^2 - 4x + 3");
    EXPECT_EQ(i, 0u);
    EXPECT_EQ(scene.getItem(0).eq.kind, Equation::Kind::ExplicitY);
    EXPECT_FALSE(scene.getItem(0).error);
    EXPECT_TRUE(scene.getParameters().empty());

    auto g = scene.compute(VP);
    ASSERT_EQ(g.items.size(), 1u);
    EXPECT_EQ(g.items[0].rgb, GraphScene::defaultColor(0));
    ASSERT_FALSE(g.items[0].lines.empty());
    EXPECT_NEAR(yAt(g, 0, 2), -1, 1e-2);
}

TEST(GraphScene, mixedKinds) {
    GraphScene scene;
    scene.addItem("y = tan(x)");
    scene.addItem("x^2 + y^2 = 4");
    scene.addItem("x = 2");
    scene.addItem("");
    scene.addItem("y = (x");
    auto g = scene.compute(VP);
    ASSERT_EQ(g.items.size(), 5u);
    EXPECT_FALSE(g.items[0].lines.empty());
    EXPECT_EQ(g.items[1].lines.size(), 1u);
    EXPECT_EQ(g.items[2].lines.size(), 1u);
    EXPECT_TRUE(g.items[3].lines.empty());
    EXPECT_FALSE(g.items[3].error);  // empty lines are not an error
    EXPECT_TRUE(g.items[4].lines.empty());
    ASSERT_TRUE(g.items[4].error);
    EXPECT_EQ(g.items[4].error->code, ParseErrorCode::UnbalancedParen);
    // Distinct default colours
    EXPECT_NE(g.items[0].rgb, g.items[1].rgb);
}

TEST(GraphScene, autoParameter) {
    GraphScene scene;
    scene.addItem("y = a x^2");
    ASSERT_EQ(scene.getParameters().size(), 1u);
    const Parameter* a = scene.findParameter("a");
    ASSERT_NE(a, nullptr);
    EXPECT_EQ(a->source, Source::Auto);
    EXPECT_DOUBLE_EQ(a->value, 1);
    EXPECT_TRUE(a->hasSlider());

    EXPECT_NEAR(yAt(scene.compute(VP), 0, 2), 4, 1e-2);
    EXPECT_TRUE(scene.setParameterValue("a", 2));
    EXPECT_NEAR(yAt(scene.compute(VP), 0, 2), 8, 1e-2);

    // Editing the text keeps the value
    scene.setItemText(0, "y = a x^2 + 1");
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->value, 2);

    // The parameter disappears when it is no longer used
    scene.setItemText(0, "y = x");
    EXPECT_TRUE(scene.getParameters().empty());
    EXPECT_FALSE(scene.setParameterValue("a", 3));
}

TEST(GraphScene, sliderDefinition) {
    GraphScene scene;
    scene.addItem("y = a x");
    scene.addItem("a = 3");
    const Parameter* a = scene.findParameter("a");
    ASSERT_NE(a, nullptr);
    EXPECT_EQ(a->source, Source::Slider);
    EXPECT_EQ(a->item, std::optional<size_t>(1));
    EXPECT_DOUBLE_EQ(a->value, 3);
    EXPECT_NEAR(yAt(scene.compute(VP), 0, 2), 6, 1e-2);

    // Moving the slider rewrites the defining line
    EXPECT_TRUE(scene.setParameterValue("a", 0.1 + 0.2));
    EXPECT_EQ(scene.getItem(1).text, "a = 0.3");
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->value, 0.3);

    // The range is widened to include a typed value
    scene.setItemText(1, "a = 25");
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->max, 25);
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->min, -10);

    EXPECT_TRUE(scene.setParameterRange("a", 0, 5, 0.5));
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->value, 5);  // clamped
    EXPECT_EQ(scene.getItem(1).text, "a = 5");
    EXPECT_DOUBLE_EQ(scene.findParameter("a")->max, 5);
}

TEST(GraphScene, derivedParameter) {
    GraphScene scene;
    scene.addItem("b = 2a + 1");
    scene.addItem("a = 3");
    scene.addItem("y = b");
    const Parameter* b = scene.findParameter("b");
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->source, Source::Derived);
    EXPECT_FALSE(b->hasSlider());
    EXPECT_DOUBLE_EQ(b->value, 7);
    EXPECT_FALSE(scene.setParameterValue("b", 1));
    EXPECT_NEAR(yAt(scene.compute(VP), 2, 0), 7, 1e-9);

    scene.setParameterValue("a", 4);
    EXPECT_DOUBLE_EQ(scene.findParameter("b")->value, 9);
}

TEST(GraphScene, circularAndDuplicateDefinitions) {
    GraphScene scene;
    scene.addItem("a = b");
    scene.addItem("b = a");
    ASSERT_TRUE(scene.getItem(0).error);
    EXPECT_EQ(scene.getItem(0).error->code, ParseErrorCode::CircularDefinition);
    ASSERT_TRUE(scene.getItem(1).error);
    EXPECT_EQ(scene.getItem(1).error->code, ParseErrorCode::CircularDefinition);

    GraphScene dup;
    dup.addItem("a = 1");
    dup.addItem("a = 2");
    EXPECT_FALSE(dup.getItem(0).error);
    ASSERT_TRUE(dup.getItem(1).error);
    EXPECT_EQ(dup.getItem(1).error->code, ParseErrorCode::DuplicateDefinition);
    EXPECT_DOUBLE_EQ(dup.findParameter("a")->value, 1);
}

TEST(GraphScene, removeAndVisibility) {
    GraphScene scene;
    scene.addItem("y = c x");
    scene.addItem("y = 2");
    EXPECT_NE(scene.findParameter("c"), nullptr);
    scene.setItemVisible(1, false);
    auto g = scene.compute(VP);
    EXPECT_FALSE(g.items[0].lines.empty());
    EXPECT_TRUE(g.items[1].lines.empty());

    scene.removeItem(0);
    EXPECT_EQ(scene.getItems().size(), 1u);
    EXPECT_EQ(scene.findParameter("c"), nullptr);
    scene.removeItem(7);  // ignored
    EXPECT_EQ(scene.getItems().size(), 1u);

    scene.setItemColor(0, 0x123456);
    EXPECT_EQ(scene.compute(VP).items[0].rgb, 0x123456u);
}
