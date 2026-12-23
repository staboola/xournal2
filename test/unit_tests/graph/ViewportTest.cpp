#include <gtest/gtest.h>

#include "graph/engine/Viewport.h"

using namespace xoj::graph;

TEST(GraphViewport, standardHasEqualAspect) {
    auto vp = Viewport::standard(400, 300);
    EXPECT_DOUBLE_EQ(vp.xMin, -10);
    EXPECT_DOUBLE_EQ(vp.xMax, 10);
    EXPECT_DOUBLE_EQ(vp.yMin, -7.5);
    EXPECT_DOUBLE_EQ(vp.yMax, 7.5);
    EXPECT_TRUE(vp.hasEqualAspect());
    EXPECT_TRUE(vp.isValid());
}

TEST(GraphViewport, screenMapping) {
    auto vp = Viewport::standard(400, 400);
    auto s = vp.toScreen({0, 0});
    EXPECT_DOUBLE_EQ(s.x, 200);
    EXPECT_DOUBLE_EQ(s.y, 200);
    s = vp.toScreen({-10, 10});
    EXPECT_DOUBLE_EQ(s.x, 0);
    EXPECT_DOUBLE_EQ(s.y, 0);
    auto m = vp.toMath({400, 400});
    EXPECT_DOUBLE_EQ(m.x, 10);
    EXPECT_DOUBLE_EQ(m.y, -10);
    m = vp.toMath(vp.toScreen({3.25, -1.5}));
    EXPECT_NEAR(m.x, 3.25, 1e-12);
    EXPECT_NEAR(m.y, -1.5, 1e-12);
}

TEST(GraphViewport, zoomKeepsAnchor) {
    auto vp = Viewport::standard(400, 400);
    auto before = vp.toMath({100, 50});
    vp.zoomAt(100, 50, 2);
    auto after = vp.toMath({100, 50});
    EXPECT_NEAR(before.x, after.x, 1e-12);
    EXPECT_NEAR(before.y, after.y, 1e-12);
    EXPECT_NEAR(vp.width(), 10, 1e-12);
    EXPECT_NEAR(vp.height(), 10, 1e-12);

    vp.zoomAt(100, 50, 0.5);
    EXPECT_NEAR(vp.width(), 20, 1e-12);

    // Limits
    for (int i = 0; i < 200; i++) {
        vp.zoomAt(200, 200, 10);
    }
    EXPECT_GE(vp.width(), Viewport::MIN_RANGE * 0.999);
    EXPECT_TRUE(vp.isValid());
    for (int i = 0; i < 400; i++) {
        vp.zoomAt(200, 200, 0.1);
    }
    EXPECT_LE(vp.width(), Viewport::MAX_RANGE * 1.001);
    EXPECT_TRUE(vp.isValid());
    vp.zoomAt(200, 200, 0);  // ignored
    vp.zoomAt(200, 200, -1);
    EXPECT_TRUE(vp.isValid());
}

TEST(GraphViewport, pan) {
    auto vp = Viewport::standard(400, 400);
    // Dragging the content 20 px to the right and 40 px down shows what was left of and above the view
    vp.panPx(20, 40);
    EXPECT_DOUBLE_EQ(vp.xMin, -11);
    EXPECT_DOUBLE_EQ(vp.xMax, 9);
    EXPECT_DOUBLE_EQ(vp.yMin, -8);
    EXPECT_DOUBLE_EQ(vp.yMax, 12);
}

TEST(GraphViewport, resizeKeepsScaleAndCentre) {
    auto vp = Viewport::standard(400, 400);
    vp.resize(800, 200);
    EXPECT_DOUBLE_EQ(vp.xMin, -20);
    EXPECT_DOUBLE_EQ(vp.xMax, 20);
    EXPECT_DOUBLE_EQ(vp.yMin, -5);
    EXPECT_DOUBLE_EQ(vp.yMax, 5);
    EXPECT_TRUE(vp.hasEqualAspect());

    vp.resize(0, -5);  // clamped to 1 px
    EXPECT_TRUE(vp.isValid());
}

TEST(GraphViewport, setEqualAspect) {
    Viewport vp;
    vp.xMin = 0;
    vp.xMax = 4;
    vp.yMin = -100;
    vp.yMax = 100;
    vp.widthPx = 400;
    vp.heightPx = 200;
    EXPECT_FALSE(vp.hasEqualAspect());
    vp.setEqualAspect();
    EXPECT_TRUE(vp.hasEqualAspect());
    EXPECT_DOUBLE_EQ(vp.yMin, -1);
    EXPECT_DOUBLE_EQ(vp.yMax, 1);
}
