/// @module RingLayout
/// @also CarLightsLayout, Rings241Layout, SingleColumnLayout, TubesLayout, PanelLayout, PanelMapLayout, PanelsLayout, GridLayout, GridBlacksLayout

#include "doctest.h"
#include "light/drivers/Hub75Canvas.h"
#include "light/layouts/CarLightsLayout.h"
#include "light/layouts/GridBlacksLayout.h"
#include "light/layouts/GridLayout.h"
#include "light/layouts/PanelMapLayout.h"
#include "light/layouts/PanelsLayout.h"
#include "light/layouts/Rings241Layout.h"
#include "light/layouts/TubesLayout.h"
#include "layout_lights.h"   // Light, lightsOf

#include <tuple>
#include <vector>

// A layout built from another layout's geometry places exactly what that layout places: these pin the reuse, so a change to a part's geometry reaches every layout made of it.

namespace {

using mm::test::Light;
using mm::test::lightsOf;
std::vector<Light> ring(mm::lengthType cx, mm::lengthType cy, uint8_t n, uint16_t angleFirst, uint16_t rotation, bool clockwise, uint8_t scale) {
    mm::RingLayout r;
    r.centerX = cx;
    r.centerY = cy;
    r.nrOfLEDs = n;
    r.angleFirst = angleFirst;
    r.rotation = rotation;
    r.clockwise = clockwise;
    r.scale = scale;
    return lightsOf(r);
}

} // namespace

TEST_CASE("a Ring layout without a center places itself by its own size, and one with a center is shifted there") {
    mm::RingLayout r;
    r.nrOfLEDs = 24;
    r.rotation = 90;   // a partial arc, so the count is the filter's
    const auto own = lightsOf(r);
    CHECK(own.size() == r.lightCount());
    const mm::lengthType c = static_cast<mm::lengthType>(1.1f * mm::RingLayout::radius(24));
    CHECK(own == ring(c, c, 24, 0, 90, true, 1));
    const auto moved = ring(c + 5, c + 2, 24, 0, 90, true, 1);
    REQUIRE(moved.size() == own.size());
    for (size_t i = 0; i < own.size(); i++)
        CHECK(moved[i] == Light{static_cast<mm::lengthType>(own[i].x + 5), static_cast<mm::lengthType>(own[i].y + 2), 0});
}

TEST_CASE("car lights are Ring layouts' rings and two strips, each with a quarter arc and an upright") {
    for (uint8_t scale : {1, 2, 3}) {
        mm::CarLightsLayout car;
        car.scale = scale;
        std::vector<Light> want;
        const auto add = [&](const std::vector<Light>& part) { want.insert(want.end(), part.begin(), part.end()); };
        const auto at = [](int x, int y) { return Light{static_cast<mm::lengthType>(x), static_cast<mm::lengthType>(y), 0}; };
        // The four lamps: rings from 90 degrees about each lamp's center, the outer two with a ring of 32 more.
        for (auto [cx, cy, rings] : {std::tuple{20, 8, 5}, std::tuple{9, 6, 6}, std::tuple{34, 8, 5}, std::tuple{45, 6, 6}})
            for (uint8_t n : {1, 8, 12, 16, 24, 32}) {
                if (rings-- == 0) break;
                add(ring(static_cast<mm::lengthType>(cx), static_cast<mm::lengthType>(cy), n, 90, 360, true, scale));
            }
        // The left strip walks back, its arc turns clockwise, and its upright stands at x 0.
        for (int x = 25 * scale; x >= 9 * scale; x--) want.push_back(at(x, 15 * scale));
        add(ring(9, 6, 52, 180, 90, true, scale));
        for (int y = 5; y >= 1; y--) want.push_back(at(0, y * scale));
        // The right strip walks out, its arc turns counter-clockwise, and its upright stands at the far edge.
        for (int x = 28 * scale; x <= 44 * scale; x++) want.push_back(at(x, 15 * scale));
        add(ring(45, 6, 52, 180, 90, false, scale));
        for (int y = 5; y >= 1; y--) want.push_back(at(53 * scale, y * scale));
        const auto v = lightsOf(car);
        CHECK(v.size() == car.lightCount());
        CHECK(v == want);
    }
}

TEST_CASE("the 241 disc is nine Ring layout rings about one center") {
    mm::Rings241Layout disc;
    const auto v = lightsOf(disc);
    REQUIRE(v.size() == 241);
    const auto outer = ring(static_cast<mm::lengthType>(static_cast<uint8_t>(1.1f * mm::RingLayout::radius(60))),
                            static_cast<mm::lengthType>(static_cast<uint8_t>(1.1f * mm::RingLayout::radius(60))), 60, 0, 360, true, disc.scale);
    CHECK(std::vector<Light>(v.end() - 60, v.end()) == outer);
}

TEST_CASE("a tube is a Single Column layout's column at the tube's x") {
    mm::TubesLayout tubes;
    tubes.nrOfTubes = 2;
    tubes.ledsPerTube = 5;
    tubes.tubeDistance = 3;
    tubes.reversed = true;
    mm::SingleColumnLayout column;
    column.height = 5;
    column.xposition = 3;
    column.reversed_order = true;
    const auto v = lightsOf(tubes);
    REQUIRE(v.size() == 10);
    CHECK(std::vector<Light>(v.begin() + 5, v.end()) == lightsOf(column));
}

TEST_CASE("a Panels tile is a Panel layout shifted to its place in the grid") {
    mm::PanelsLayout wall;
    wall.horizontalPanels = 2;
    wall.verticalPanels = 1;
    wall.panelWidth = 4;
    wall.panelHeight = 3;
    mm::PanelLayout panel;
    panel.panelWidth = 4;
    panel.panelHeight = 3;
    const auto v = lightsOf(wall);
    const auto one = lightsOf(panel);
    REQUIRE(v.size() == 2 * one.size());
    for (size_t i = 0; i < one.size(); i++) {
        CHECK(v[i] == one[i]);
        CHECK(v[one.size() + i] == Light{static_cast<mm::lengthType>(one[i].x + 4), one[i].y, one[i].z});
    }
}

TEST_CASE("a GridBlacks without dark columns places what a Grid places") {
    mm::GridBlacksLayout blacks;
    blacks.width = 5;
    blacks.height = 3;
    blacks.serpentine = true;
    mm::GridLayout grid;
    grid.width = 5;
    grid.height = 3;
    grid.serpentine = true;
    CHECK(lightsOf(blacks) == lightsOf(grid));
}

TEST_CASE("a later part continues the numbering and stops at the light cap, the safe-mode boot's 1024") {
    mm::GridLayout first;  first.width = 1023; first.height = 1;
    mm::GridLayout second; second.width = 2;   second.height = 1;
    std::vector<std::tuple<mm::nrOfLightsType, mm::lengthType>> placed;
    mm::CoordSink sink{[](void* c, mm::nrOfLightsType i, mm::lengthType x, mm::lengthType, mm::lengthType) {
        static_cast<std::vector<std::tuple<mm::nrOfLightsType, mm::lengthType>>*>(c)->emplace_back(i, x);
    }, nullptr, &placed};
    mm::LightEmitter e{&sink, 1024};
    e.place(first);
    e.place(second, 0, 1);
    REQUIRE(placed.size() == 1024);
    CHECK(placed.back() == std::make_tuple(mm::nrOfLightsType(1023), mm::lengthType(0)));   // the second part's first light
    for (const auto& [i, x] : placed) CHECK(i < 1024);
}

TEST_CASE("PanelsLayout rotateP rotates every odd panel pass 180 degrees, walking from the opposite corner") {
    // Stacked 1x2 panels (like two 128x64 panels in a 1x2 chain) with plain rows inside each panel.
    mm::PanelsLayout stack;
    stack.horizontalPanels = 1;
    stack.verticalPanels = 2;
    stack.panelWidth = 4;
    stack.panelHeight = 3;
    stack.snake = false;
    stack.rotateP = true;

    const auto v = lightsOf(stack);
    REQUIRE(v.size() == 24);
    // Pass 0 (top panel, y = 0..2): upright from (0, 0) to (3, 2).
    CHECK(v[0] == Light{0, 0, 0});
    CHECK(v[1] == Light{1, 0, 0});
    CHECK(v[4] == Light{0, 1, 0});
    CHECK(v[11] == Light{3, 2, 0});
    // Pass 1 (bottom panel, y = 3..5): rotated 180 degrees from (3, 5) back to (0, 3).
    CHECK(v[12] == Light{3, 5, 0});
    CHECK(v[13] == Light{2, 5, 0});
    CHECK(v[16] == Light{3, 4, 0});
    CHECK(v[23] == Light{0, 3, 0});

    // In YX outer order, the pass axis is x, so column 1 rotates 180 degrees while column 0 stays upright.
    mm::PanelsLayout side;
    side.horizontalPanels = 2;
    side.verticalPanels = 1;
    side.wiringOrderP = 1;
    side.panelWidth = 4;
    side.panelHeight = 3;
    side.snake = false;
    side.rotateP = true;
    const auto h = lightsOf(side);
    REQUIRE(h.size() == 24);
    CHECK(h[0] == Light{0, 0, 0});
    CHECK(h[12] == Light{7, 2, 0});
    CHECK(h[13] == Light{6, 2, 0});
    CHECK(h[23] == Light{4, 0, 0});
}

TEST_CASE("PanelsLayout rotateP rotates even-sized serpentine panels 180 degrees in both XY and YX wiring") {
    // 4x2 panel with snake=true in XY: pass 1 must start at (3, 3) (rotated 180 deg of (0, 0)), not (0, 3) (mirrored).
    mm::PanelsLayout xy;
    xy.horizontalPanels = 1;
    xy.verticalPanels = 2;
    xy.panelWidth = 4;
    xy.panelHeight = 2;
    xy.wiringOrder = 0;
    xy.snake = true;
    xy.rotateP = true;
    const auto v = lightsOf(xy);
    REQUIRE(v.size() == 16);
    CHECK(v[8] == Light{3, 3, 0});
    for (size_t k = 0; k < 8; k++) {
        CHECK(v[8 + k] == Light{static_cast<mm::lengthType>(3 - v[k].x), static_cast<mm::lengthType>(2 + (1 - v[k].y)), 0});
    }

    // 2x4 panel with snake=true in YX: pass 1 (x = 2..3) must be an exact 180-degree rotation of pass 0.
    mm::PanelsLayout yx;
    yx.horizontalPanels = 2;
    yx.verticalPanels = 1;
    yx.wiringOrderP = 1;
    yx.panelWidth = 2;
    yx.panelHeight = 4;
    yx.wiringOrder = 1;
    yx.snake = true;
    yx.rotateP = true;
    const auto h = lightsOf(yx);
    REQUIRE(h.size() == 16);
    CHECK(h[8] == Light{3, 3, 0});
    for (size_t k = 0; k < 8; k++) {
        CHECK(h[8 + k] == Light{static_cast<mm::lengthType>(2 + (1 - h[k].x)), static_cast<mm::lengthType>(3 - h[k].y), 0});
    }
}

TEST_CASE("PanelMapLayout rotates each panel independently in 90-degree clockwise steps and satisfies PanelWalk") {
    mm::PanelMapLayout map;
    map.panelWidth = 4;
    map.panelHeight = 2;
    map.snake = false;
    // Panel 0 (id=1): (0, 0), 0°  -> occupies [0..3] x [0..1]
    uint32_t id1 = 0, id2 = 0, id3 = 0;
    REQUIRE(map.addListRow(id1));   // auto-placed at (4, 0)
    REQUIRE(map.setListRowField(id1, "rotation", "{\"value\":1}"));   // 90° CW -> occupies [4..5] x [0..3]
    REQUIRE(map.addListRow(id2));   // auto-placed at (6, 0) using rotated footprint width = panelHeight (2)
    REQUIRE(map.setListRowField(id2, "x", "{\"value\":0}"));
    REQUIRE(map.setListRowField(id2, "y", "{\"value\":2}"));
    REQUIRE(map.setListRowField(id2, "rotation", "{\"value\":2}"));   // 180° -> occupies [0..3] x [2..3]
    REQUIRE(map.addListRow(id3));
    REQUIRE(map.setListRowField(id3, "x", "{\"value\":6}"));
    REQUIRE(map.setListRowField(id3, "y", "{\"value\":0}"));
    REQUIRE(map.setListRowField(id3, "rotation", "{\"value\":3}"));   // 270° CW -> occupies [6..7] x [0..3]

    const auto v = lightsOf(map);
    REQUIRE(v.size() == 32);
    CHECK(map.lightCount() == 32);
    // Panel 0 (0°): top-left (0,0) -> (3,0), row 1 (0,1) -> (3,1)
    CHECK(v[0] == Light{0, 0, 0});
    CHECK(v[3] == Light{3, 0, 0});
    CHECK(v[4] == Light{0, 1, 0});
    // Panel 1 (90° CW at 4,0): local (0,0) -> (5,0), local (3,0) -> (5,3), local (0,1) -> (4,0)
    CHECK(v[8]  == Light{5, 0, 0});
    CHECK(v[11] == Light{5, 3, 0});
    CHECK(v[12] == Light{4, 0, 0});
    // Panel 2 (180° at 0,2): local (0,0) -> (3,3), local (3,0) -> (0,3), local (0,1) -> (3,2)
    CHECK(v[16] == Light{3, 3, 0});
    CHECK(v[19] == Light{0, 3, 0});
    CHECK(v[20] == Light{3, 2, 0});
    // Panel 3 (270° CW at 6,0): local (0,0) -> (6,3), local (3,0) -> (6,0), local (0,1) -> (7,3)
    CHECK(v[24] == Light{6, 3, 0});
    CHECK(v[27] == Light{6, 0, 0});
    CHECK(v[28] == Light{7, 3, 0});

    // HUB75 PanelWalk accepts all four rotations cleanly on the same chain.
    mm::PanelWalk walk(map.panelHeight, map.panelWidth);
    for (uint32_t i = 0; i < v.size(); i++) walk.light(i, v[i].x, v[i].y);
    CHECK(walk.firstOffPanel() == mm::PanelWalk::kNone);
}

TEST_CASE("PanelMapLayout supports reorder, delete, bounds rejection, and JSON round-trip") {
    mm::PanelMapLayout map;
    map.panelWidth = 4;
    map.panelHeight = 2;
    uint32_t id2 = 0, id3 = 0;
    REQUIRE(map.addListRow(id2));
    REQUIRE(map.addListRow(id3));
    CHECK(map.listRowCount() == 3);
    // Bounds validation rejects out-of-range fields.
    CHECK_FALSE(map.setListRowField(id2, "x", "{\"value\":-1}"));
    CHECK_FALSE(map.setListRowField(id2, "x", "{\"value\":5000}"));
    CHECK_FALSE(map.setListRowField(id2, "rotation", "{\"value\":4}"));
    REQUIRE(map.setListRowField(id2, "x", "{\"value\":8}"));
    REQUIRE(map.setListRowField(id2, "y", "{\"value\":4}"));
    REQUIRE(map.setListRowField(id2, "rotation", "{\"value\":2}"));
    // Missing or non-integer values must fail without resetting saved x, y, or rotation to 0.
    const auto beforeInvalid = lightsOf(map);
    CHECK_FALSE(map.setListRowField(id2, "rotation", "{\"field\":\"rotation\"}"));
    CHECK_FALSE(map.setListRowField(id2, "x", "{\"field\":\"x\",\"value\":null}"));
    CHECK_FALSE(map.setListRowField(id2, "y", "{\"field\":\"y\",\"value\":\"bad\"}"));
    CHECK_FALSE(map.setListRowField(id2, "rotation", "{\"field\":\"rotation\",\"value\":1.5}"));
    CHECK_FALSE(map.setListRowField(id2, "rotation", "{\"field\":\"rotation\",\"value\":true}"));
    CHECK(lightsOf(map) == beforeInvalid);
    // Reorder id3 ahead of id2, then delete row id=1.
    REQUIRE(map.moveListRow(id3, 1));
    REQUIRE(map.deleteListRow(1));
    REQUIRE(map.listRowCount() == 2);

    // Serialize saved rows and restore into a fresh PanelMapLayout.
    mm::JsonSink sink;
    sink.append("{\"panels\":[");
    for (mm::ListRow r = 0; r < map.listRowCount(); r++) {
        if (r) sink.append(",");
        map.writeListRowSaved(sink, r);
    }
    sink.append("]}");

    mm::PanelMapLayout restored;
    restored.panelWidth = 4;
    restored.panelHeight = 2;
    REQUIRE(restored.restoreList(sink.data(), "panels"));
    CHECK(restored.listRowCount() == 2);
    CHECK(lightsOf(restored) == lightsOf(map));
}

struct MaskTally {
    int lit = 0;
    int gaps = 0;
    mm::PanelWalk walk;
};

static MaskTally tallyMask(const mm::PanelMapLayout& wall) {
    MaskTally tally{0, 0, mm::PanelWalk(wall.panelHeight, wall.panelWidth)};
    wall.placeLights(mm::CoordSink{
        [](void* c, mm::nrOfLightsType i, mm::lengthType x, mm::lengthType y, mm::lengthType) {
            auto* t = static_cast<MaskTally*>(c);
            t->lit++;
            t->walk.light(i, x, y);
        },
        [](void* c, mm::nrOfLightsType i, mm::lengthType x, mm::lengthType y, mm::lengthType) {
            auto* t = static_cast<MaskTally*>(c);
            t->gaps++;
            t->walk.light(i, x, y);
        },
        &tally});
    return tally;
}

TEST_CASE("PanelMapLayout mirrorX, mirrorY and circular mask preserve PanelWalk and mark corners as gaps") {
    // Stacked 2x (4x2) -> 4x4 square wall, matching stacked128.mll's controls at small scale.
    mm::PanelMapLayout wall;
    wall.panelWidth = 4;
    wall.panelHeight = 2;
    wall.snake = false;
    uint32_t id2 = 0;
    REQUIRE(wall.addListRow(id2));
    REQUIRE(wall.setListRowField(id2, "x", "{\"value\":0}"));
    REQUIRE(wall.setListRowField(id2, "y", "{\"value\":2}"));
    wall.mirrorX = true;
    wall.mirrorY = true;
    CHECK_FALSE(wall.hasGaps());

    const auto mirrored = lightsOf(wall);
    REQUIRE(mirrored.size() == 16);
    // Panel 0 (originally y=0..1, x=0..3) mirrors across 4x4 to (3,3) -> (0,3), then (3,2) -> (0,2).
    CHECK(mirrored[0] == Light{3, 3, 0});
    CHECK(mirrored[3] == Light{0, 3, 0});
    CHECK(mirrored[4] == Light{3, 2, 0});
    // Panel 1 (originally y=2..3, x=0..3) mirrors across 4x4 to (3,1) -> (0,1), then (3,0) -> (0,0).
    CHECK(mirrored[8]  == Light{3, 1, 0});
    CHECK(mirrored[15] == Light{0, 0, 0});
    mm::PanelWalk walk(wall.panelHeight, wall.panelWidth);
    for (uint32_t i = 0; i < mirrored.size(); i++) walk.light(i, mirrored[i].x, mirrored[i].y);
    CHECK(walk.firstOffPanel() == mm::PanelWalk::kNone);

    // Circle mask turns the four outer corners of the 4x4 wall into gaps while keeping the 12 inner pixels lit.
    wall.shape = mm::PanelMapLayout::kShapeCircle;
    CHECK(wall.hasGaps());
    const auto tally = tallyMask(wall);
    CHECK(tally.lit == 12);
    CHECK(tally.gaps == 4);
    CHECK(tally.walk.firstOffPanel() == mm::PanelWalk::kNone);
}

TEST_CASE("PanelMapLayout circle and ellipse masks diverge on a non-square 8x4 wall") {
    // One 8x4 panel distinguishes an inscribed circle (d=4 -> 12 lit) from a full-span ellipse (28 lit).
    mm::PanelMapLayout wall;
    wall.panelWidth = 8;
    wall.panelHeight = 4;
    wall.snake = false;

    wall.shape = mm::PanelMapLayout::kShapeCircle;
    CHECK(wall.hasGaps());
    const auto circle = tallyMask(wall);
    CHECK(circle.lit == 12);
    CHECK(circle.gaps == 20);
    CHECK(circle.walk.firstOffPanel() == mm::PanelWalk::kNone);

    wall.shape = mm::PanelMapLayout::kShapeEllipse;
    CHECK(wall.hasGaps());
    const auto ellipse = tallyMask(wall);
    CHECK(ellipse.lit == 28);
    CHECK(ellipse.gaps == 4);
    CHECK(ellipse.walk.firstOffPanel() == mm::PanelWalk::kNone);
}
