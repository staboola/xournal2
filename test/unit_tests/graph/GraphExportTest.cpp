#include <algorithm>
#include <cmath>

#include <gtest/gtest.h>

#include "graph/engine/GraphExport.h"

using namespace xoj::graph;
using Role = PageLine::Role;

namespace {
const Viewport VP = Viewport::standard(400, 400);  // [-10, 10]^2

std::vector<const PageLine*> linesWith(const PageGraph& pg, Role role) {
    std::vector<const PageLine*> out;
    for (const auto& l: pg.lines) {
        if (l.role == role) {
            out.push_back(&l);
        }
    }
    return out;
}

const PageLabel* findLabel(const PageGraph& pg, std::string_view text) {
    for (const auto& l: pg.labels) {
        if (l.text == text) {
            return &l;
        }
    }
    return nullptr;
}

void expectInBox(const PageGraph& pg) {
    for (const auto& l: pg.lines) {
        EXPECT_GE(l.pts.size(), 2u);
        for (const auto& p: l.pts) {
            EXPECT_GE(p.x, -1e-9);
            EXPECT_LE(p.x, pg.width + 1e-9);
            EXPECT_GE(p.y, -1e-9);
            EXPECT_LE(p.y, pg.height + 1e-9);
        }
    }
}
}  // namespace

TEST(GraphExport, straightLineIsTwoPoints) {
    GraphScene scene;
    scene.addItem("y = x");
    ExportOptions opt;
    opt.widthPt = 200;
    opt.heightPt = 200;
    auto pg = exportToPage(scene, VP, opt);
    EXPECT_DOUBLE_EQ(pg.width, 200);
    EXPECT_DOUBLE_EQ(pg.height, 200);
    expectInBox(pg);

    auto curves = linesWith(pg, Role::Curve);
    ASSERT_EQ(curves.size(), 1u);
    ASSERT_EQ(curves[0]->pts.size(), 2u);
    // y = x goes from bottom left to top right; page y points down
    EXPECT_NEAR(curves[0]->pts.front().x, 0, 1e-3);
    EXPECT_NEAR(curves[0]->pts.front().y, 200, 1e-3);
    EXPECT_NEAR(curves[0]->pts.back().x, 200, 1e-3);
    EXPECT_NEAR(curves[0]->pts.back().y, 0, 1e-3);
    EXPECT_EQ(curves[0]->rgb, GraphScene::defaultColor(0));
    EXPECT_DOUBLE_EQ(curves[0]->width, opt.curveWidth);
    EXPECT_EQ(curves[0]->item, 0u);
}

TEST(GraphExport, axesTicksAndLabels) {
    GraphScene scene;
    ExportOptions opt;
    opt.widthPt = 200;
    opt.heightPt = 200;
    auto pg = exportToPage(scene, VP, opt);
    expectInBox(pg);

    auto axes = linesWith(pg, Role::Axis);
    ASSERT_EQ(axes.size(), 2u);
    // x-axis in the middle, horizontal
    EXPECT_NEAR(axes[0]->pts[0].y, 100, 1e-9);
    EXPECT_NEAR(axes[0]->pts[1].y, 100, 1e-9);
    // y-axis in the middle, vertical
    EXPECT_NEAR(axes[1]->pts[0].x, 100, 1e-9);
    EXPECT_NEAR(axes[1]->pts[1].x, 100, 1e-9);

    auto arrows = linesWith(pg, Role::Arrow);
    ASSERT_EQ(arrows.size(), 2u);
    EXPECT_EQ(arrows[0]->pts.size(), 3u);
    EXPECT_TRUE(linesWith(pg, Role::Grid).empty());
    EXPECT_FALSE(linesWith(pg, Role::Tick).empty());

    // 200 pt / 40 pt per tick: a step of 5 units; ticks at the very ends are left out
    const PageLabel* five = findLabel(pg, "5");
    ASSERT_NE(five, nullptr);
    EXPECT_NEAR(five->anchor.x, 150, 1e-9);
    EXPECT_GT(five->anchor.y, 100);
    EXPECT_EQ(five->align, PageLabel::Align::TopCenter);
    EXPECT_NE(findLabel(pg, "-5"), nullptr);
    EXPECT_EQ(std::count_if(pg.labels.begin(), pg.labels.end(), [](const PageLabel& l) { return l.text == "0"; }), 1);
    EXPECT_NE(findLabel(pg, "x"), nullptr);
    EXPECT_NE(findLabel(pg, "y"), nullptr);
    for (const auto& l: pg.labels) {
        EXPECT_EQ(l.text.find("e"), std::string::npos) << l.text;
    }

    // Options off
    opt.axes = false;
    opt.labels = false;
    pg = exportToPage(scene, VP, opt);
    EXPECT_TRUE(pg.lines.empty());
    EXPECT_TRUE(pg.labels.empty());
}

TEST(GraphExport, grid) {
    GraphScene scene;
    ExportOptions opt;
    opt.grid = true;
    opt.widthPt = 240;
    opt.heightPt = 240;
    auto pg = exportToPage(scene, VP, opt);
    expectInBox(pg);
    auto grid = linesWith(pg, Role::Grid);
    EXPECT_GE(grid.size(), 8u);
    for (const auto* g: grid) {
        EXPECT_EQ(g->rgb, opt.gridRgb);
        EXPECT_DOUBLE_EQ(g->width, opt.gridWidth);
    }
    // Grid lines come first (below everything else)
    EXPECT_EQ(pg.lines.front().role, Role::Grid);
}

TEST(GraphExport, circleStaysRound) {
    GraphScene scene;
    scene.addItem("x^2 + y^2 = 4");
    ExportOptions opt;
    opt.widthPt = 200;
    opt.heightPt = 200;
    auto pg = exportToPage(scene, VP, opt);
    auto curves = linesWith(pg, Role::Curve);
    ASSERT_EQ(curves.size(), 1u);
    const auto& pts = curves[0]->pts;
    EXPECT_EQ(pts.front(), pts.back());
    // Radius 2 units = 20 pt around the centre (100, 100)
    for (const auto& p: pts) {
        EXPECT_NEAR(std::hypot(p.x - 100, p.y - 100), 20, 0.1);
    }
    // Simplified, but still enough points to look round
    EXPECT_GT(pts.size(), 20u);
    EXPECT_LT(pts.size(), 400u);
}

TEST(GraphExport, tangentWithoutConnectors) {
    GraphScene scene;
    scene.addItem("y = tan(x)");
    ExportOptions opt;
    opt.widthPt = 240;
    opt.heightPt = 180;
    Viewport vp = Viewport::standard(400, 300);
    auto pg = exportToPage(scene, vp, opt);
    expectInBox(pg);
    auto curves = linesWith(pg, Role::Curve);
    EXPECT_EQ(curves.size(), 7u);
    for (const auto* c: curves) {
        for (size_t i = 0; i + 1 < c->pts.size(); i++) {
            EXPECT_LT(std::abs(c->pts[i + 1].y - c->pts[i].y), 90);
        }
    }
}

TEST(GraphExport, axesOutsideTheView) {
    GraphScene scene;
    Viewport vp = VP;
    vp.xMin = 5;
    vp.xMax = 15;
    vp.yMin = 5;
    vp.yMax = 15;
    ExportOptions opt;
    auto pg = exportToPage(scene, vp, opt);
    EXPECT_TRUE(linesWith(pg, Role::Axis).empty());
    EXPECT_TRUE(pg.labels.empty());

    // With a grid, labels go along the edges
    opt.grid = true;
    pg = exportToPage(scene, vp, opt);
    EXPECT_FALSE(pg.labels.empty());
    for (const auto& l: pg.labels) {
        EXPECT_GE(l.anchor.x, 0);
        EXPECT_LE(l.anchor.x, opt.widthPt);
        EXPECT_GE(l.anchor.y, 0);
        EXPECT_LE(l.anchor.y, opt.heightPt);
    }
}
