#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

#include <gtest/gtest.h>

#include "graph/engine/PolylineOps.h"

using namespace xoj::graph;

namespace {
const Rect BOX{0, 0, 10, 10};

void expectNear(Vec2 a, Vec2 b) {
    EXPECT_NEAR(a.x, b.x, 1e-12);
    EXPECT_NEAR(a.y, b.y, 1e-12);
}
}  // namespace

TEST(GraphPolylineOps, clipInside) {
    Polyline l{{1, 1}, {2, 3}, {5, 5}};
    auto pieces = clipToRect(l, BOX);
    ASSERT_EQ(pieces.size(), 1u);
    EXPECT_EQ(pieces[0], l);
}

TEST(GraphPolylineOps, clipCrossing) {
    Polyline l{{-5, 5}, {15, 5}};
    auto pieces = clipToRect(l, BOX);
    ASSERT_EQ(pieces.size(), 1u);
    ASSERT_EQ(pieces[0].size(), 2u);
    expectNear(pieces[0][0], {0, 5});
    expectNear(pieces[0][1], {10, 5});
}

TEST(GraphPolylineOps, clipLeaveAndReenter) {
    // Goes up out of the box and comes back down
    Polyline l{{1, 5}, {3, 15}, {5, 5}, {6, 6}};
    auto pieces = clipToRect(l, BOX);
    ASSERT_EQ(pieces.size(), 2u);
    ASSERT_EQ(pieces[0].size(), 2u);
    expectNear(pieces[0][0], {1, 5});
    expectNear(pieces[0][1], {2, 10});
    ASSERT_EQ(pieces[1].size(), 3u);
    expectNear(pieces[1][0], {4, 10});
    expectNear(pieces[1][1], {5, 5});
    expectNear(pieces[1][2], {6, 6});
}

TEST(GraphPolylineOps, clipOutside) {
    EXPECT_TRUE(clipToRect(Polyline{{-5, -5}, {-1, 20}}, BOX).empty());
    EXPECT_TRUE(clipToRect(Polyline{{11, 0}, {11, 10}}, BOX).empty());
    EXPECT_TRUE(clipToRect(Polyline{{5, 5}}, BOX).empty());
    EXPECT_TRUE(clipToRect(Polyline{}, BOX).empty());
}

TEST(GraphPolylineOps, rdp) {
    Polyline straight;
    for (int i = 0; i <= 100; i++) {
        straight.push_back({i * 0.1, i * 0.2});
    }
    auto s = simplifyRdp(straight, 0.01);
    ASSERT_EQ(s.size(), 2u);
    EXPECT_EQ(s.front(), straight.front());
    EXPECT_EQ(s.back(), straight.back());

    Polyline corner{{0, 0}, {1, 0}, {2, 0}, {2, 1}, {2, 2}};
    s = simplifyRdp(corner, 0.01);
    EXPECT_EQ(s, (Polyline{{0, 0}, {2, 0}, {2, 2}}));

    // A closed polygon stays closed
    Polyline square{{0, 0}, {1, 0}, {2, 0}, {2, 2}, {0, 2}, {0, 0}};
    s = simplifyRdp(square, 0.01);
    EXPECT_EQ(s.front(), s.back());
    EXPECT_EQ(s.size(), 5u);

    // A circle keeps its shape within the tolerance
    Polyline circle;
    for (int i = 0; i <= 1000; i++) {
        double t = 2 * std::numbers::pi * i / 1000;
        circle.push_back({std::cos(t), std::sin(t)});
    }
    s = simplifyRdp(circle, 0.001);
    EXPECT_LT(s.size(), 200u);
    EXPECT_GT(s.size(), 20u);
}

TEST(GraphPolylineOps, stitchClosedLoop) {
    // The 4 sides of a square, in random order and orientation
    std::vector<Vec2> pts{{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    std::vector<KeyedSegment> segs;
    for (uint64_t i = 0; i < 4; i++) {
        uint64_t j = (i + 1) % 4;
        if (i % 2 == 0) {
            segs.push_back({i, j, pts[i], pts[j]});
        } else {
            segs.push_back({j, i, pts[j], pts[i]});
        }
    }
    std::mt19937 rng(42);
    std::shuffle(segs.begin(), segs.end(), rng);
    auto lines = stitchSegments(segs);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0].size(), 5u);
    EXPECT_EQ(lines[0].front(), lines[0].back());
}

TEST(GraphPolylineOps, stitchOpenChains) {
    std::vector<KeyedSegment> segs;
    // Chain 1: keys 1-2-3-4, given from the middle
    segs.push_back({2, 3, {2, 0}, {3, 0}});
    segs.push_back({4, 3, {4, 0}, {3, 0}});
    segs.push_back({1, 2, {1, 0}, {2, 0}});
    // Chain 2: keys 10-11
    segs.push_back({10, 11, {10, 0}, {11, 0}});
    // Degenerate
    segs.push_back({20, 20, {20, 0}, {20, 0}});
    auto lines = stitchSegments(segs);
    ASSERT_EQ(lines.size(), 2u);
    ASSERT_EQ(lines[0].size(), 4u);
    // In order along the chain (either direction)
    for (size_t i = 0; i + 1 < lines[0].size(); i++) {
        EXPECT_NEAR(std::abs(lines[0][i + 1].x - lines[0][i].x), 1, 1e-12);
    }
    EXPECT_EQ(lines[1].size(), 2u);
}
