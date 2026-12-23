/*
 * Xournal++
 *
 * This file is part of the Xournal UnitTests
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#include <gtest/gtest.h>

#include "gui/WindowTiling.h"

using xoj::gui::computeTileRect;
using xoj::gui::TileSide;
using xoj::gui::tileSideFromString;

TEST(WindowTilingTest, testTileSideFromString) {
    EXPECT_EQ(tileSideFromString("left"), TileSide::Left);
    EXPECT_EQ(tileSideFromString("right"), TileSide::Right);
    EXPECT_FALSE(tileSideFromString("").has_value());
    EXPECT_FALSE(tileSideFromString("Left").has_value());
    EXPECT_FALSE(tileSideFromString("middle").has_value());
}

TEST(WindowTilingTest, testEvenWidthNoFrame) {
    GdkRectangle wa{0, 0, 1600, 1000};
    GdkRectangle l = computeTileRect(wa, TileSide::Left, 0, 0);
    GdkRectangle r = computeTileRect(wa, TileSide::Right, 0, 0);
    EXPECT_EQ(l.x, 0);
    EXPECT_EQ(l.y, 0);
    EXPECT_EQ(l.width, 800);
    EXPECT_EQ(l.height, 1000);
    EXPECT_EQ(r.x, 800);
    EXPECT_EQ(r.y, 0);
    EXPECT_EQ(r.width, 800);
    EXPECT_EQ(r.height, 1000);
}

TEST(WindowTilingTest, testOddWidthCoversWorkarea) {
    GdkRectangle wa{0, 0, 1367, 768};
    GdkRectangle l = computeTileRect(wa, TileSide::Left, 0, 0);
    GdkRectangle r = computeTileRect(wa, TileSide::Right, 0, 0);
    // No gap and no overlap
    EXPECT_EQ(l.x + l.width, r.x);
    EXPECT_EQ(l.width + r.width, wa.width);
    EXPECT_EQ(r.x + r.width, wa.x + wa.width);
}

TEST(WindowTilingTest, testWorkareaOffset) {
    // Second monitor to the right of a 1920 wide one, taskbar of 40 pixels at the top
    GdkRectangle wa{1920, 40, 2560, 1400};
    GdkRectangle l = computeTileRect(wa, TileSide::Left, 0, 0);
    GdkRectangle r = computeTileRect(wa, TileSide::Right, 0, 0);
    EXPECT_EQ(l.x, 1920);
    EXPECT_EQ(l.y, 40);
    EXPECT_EQ(l.width, 1280);
    EXPECT_EQ(l.height, 1400);
    EXPECT_EQ(r.x, 1920 + 1280);
    EXPECT_EQ(r.y, 40);
    EXPECT_EQ(r.width, 1280);
    EXPECT_EQ(r.height, 1400);
}

TEST(WindowTilingTest, testFrameExtents) {
    // Server-side decorations: 8 pixels left and right, 31 for the title bar + 8 at the bottom
    GdkRectangle wa{0, 0, 1601, 1040};
    GdkRectangle l = computeTileRect(wa, TileSide::Left, 16, 39);
    GdkRectangle r = computeTileRect(wa, TileSide::Right, 16, 39);
    // Position is the one of the frame
    EXPECT_EQ(l.x, 0);
    EXPECT_EQ(r.x, 800);
    // Size is the one of the client area
    EXPECT_EQ(l.width, 800 - 16);
    EXPECT_EQ(r.width, 801 - 16);
    EXPECT_EQ(l.height, 1040 - 39);
    EXPECT_EQ(r.height, 1040 - 39);
}

TEST(WindowTilingTest, testDegenerateValues) {
    GdkRectangle wa{0, 0, 10, 10};
    // A frame larger than the work area must not yield a non-positive size
    GdkRectangle l = computeTileRect(wa, TileSide::Left, 100, 100);
    EXPECT_GE(l.width, 1);
    EXPECT_GE(l.height, 1);
    // Negative frame sizes (e.g. inconsistent values reported before mapping) are ignored
    GdkRectangle r = computeTileRect(wa, TileSide::Right, -4, -4);
    EXPECT_EQ(r.width, 5);
    EXPECT_EQ(r.height, 10);
}
