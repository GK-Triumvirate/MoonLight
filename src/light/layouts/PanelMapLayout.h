#pragma once

#include "core/util/JsonSink.h"
#include "core/util/JsonUtil.h"
#include "light/layouts/LayoutBase.h"
#include "light/layouts/PanelLayout.h"

#include <cstring>

namespace mm {

/// An arbitrary chain of matrix panels, each placed at its own pixel origin and rotated in 90-degree steps to fit into one wall.
/// @card PanelsLayout.gif
///
/// Use this when panels do not sit in a regular grid or need per-panel 0, 90, 180 or 270 degree rotations. Every panel shares one native size and inner wiring, while the editable `panels` list sets the ribbon order, position and orientation of each panel.
///
/// @technical
///
/// Each panel runs one @ref PanelLayout walk whose local coordinates are rotated clockwise in 90-degree steps around its top-left bounding corner and shifted by `(x, y)`. Because every rotation keeps perpendicular unit row and column steps, the HUB75 panel walk validates every panel independently.
class PanelMapLayout : public LayoutBase, public ListSource {
public:
    /// The most panels one layout card holds, matching the HUB75 chain ceiling.
    static constexpr uint8_t kMaxPanels = 32;
    /// The widest pixel origin a panel row accepts; adding the max panel extent stays well inside 16 bits.
    static constexpr lengthType kMaxOffset = 4095;
    /// How many clockwise quarter-turn rotations a panel offers.
    static constexpr uint8_t kRotationCount = 4;
    /// The labels a panel row's `rotation` select shows, in quarter-turn clockwise order.
    static constexpr const char* kRotationOptions[kRotationCount] = {"0°", "90°", "180°", "270°"};
    /// The wall outline shapes `shape` selects from: full rectangle, inscribed circle, or full-span ellipse.
    enum : uint8_t { kShapeRect, kShapeCircle, kShapeEllipse, kShapeCount };
    /// The labels `shape` indexes; pixels outside a round mask become dark gaps while keeping ribbon order.
    static constexpr const char* kShapeOptions[kShapeCount] = {"rectangle", "circle", "ellipse"};

    /// Each panel's native width in lights (upright, before rotation).
    lengthType panelWidth  = 16;
    /// Each panel's height in lights (upright, before rotation).
    lengthType panelHeight = 16;
    /// Which axis a panel walks first.
    uint8_t    wiringOrder = 0;
    /// Whether a panel's x counts up.
    bool       incX        = true;
    /// Whether its y counts up.
    bool       incY        = true;
    /// Serpentine inside each panel: alternate lines run in reverse.
    bool       snake       = false;
    /// Flip the assembled wall left to right.
    bool       mirrorX     = false;
    /// Flip the assembled wall top to bottom.
    bool       mirrorY     = false;
    /// Wall outline mask: rectangle, circle, or ellipse (corners stay dark).
    uint8_t    shape       = kShapeRect;

    /// Start with one upright panel at the origin so a freshly added card already carries lights.
    PanelMapLayout() {
        panels_[0] = {1, 0, 0, 0};
        count_ = 1;
        nextId_ = 2;
    }

    /// The controls a user sets on the card: shared panel geometry, wall orientation/mask, and the editable panel list.
    void defineControls() override {
        controls_.addControl("panelWidth",  panelWidth,  1, 512);
        controls_.addControl("panelHeight", panelHeight, 1, 512);
        controls_.addControl("mirrorX",     mirrorX);
        controls_.addControl("mirrorY",     mirrorY);
        controls_.addSelect("shape",        shape, kShapeOptions, kShapeCount);
        controls_.addSelect("wiringOrder",  wiringOrder, PanelLayout::kWiringOptions, PanelLayout::kWiringCount);
        controls_.addControl("X++",         incX);
        controls_.addControl("Y++",         incY);
        controls_.addControl("snake",       snake);
        /// Panels in physical ribbon order; drag to reorder or expand to edit.
        /// @field x Left edge of this panel on the wall, in pixels.
        /// @field y Top edge of this panel on the wall, in pixels.
        /// @field rotation Clockwise rotation of this panel on the wall: 0, 90, 180 or 270 degrees.
        controls_.addList("panels", *this);
    }

    /// The catalog tags: 💫, a MoonLight origin.
    const char* tags() const override { return "💫"; }
    /// How many axes this layout places lights on.
    Dim dimensions() const override { return Dim::D2; }
    /// True when a circular or elliptical mask turns corner pixels into dark gaps.
    bool hasGaps() const override { return shape != kShapeRect; }

    /// How many lights the configured panels place.
    nrOfLightsType lightCount() const override {
        const uint64_t perPanel = static_cast<uint64_t>(panelWidth) * panelHeight;
        return clampedCount(static_cast<uint64_t>(count_) * perPanel);
    }

    /// Emit every light's coordinate, walking each panel in list order through its rotation, pixel origin, wall mirror and outline mask.
    void placeLights(const CoordSink& sink) const override {
        LightEmitter e{&sink, lightCount()};
        PanelLayout panel;
        panel.panelWidth = panelWidth;
        panel.panelHeight = panelHeight;
        panel.wiringOrder = wiringOrder;
        panel.incX = incX;
        panel.incY = incY;
        panel.snake = snake;
        uint32_t wallW = 0, wallH = 0;
        wallBounds(wallW, wallH);
        for (uint8_t i = 0; i < count_; i++) placePanel(e, panel, panels_[i], wallW, wallH);
    }

    // --- ListSource: the editable panel chain --------------------------------------------------

    /// Editable: users add, remove, reorder and edit panels directly on the card.
    bool isEditableList() const override { return true; }

    /// How many panels are currently in the chain.
    ListRow listRowCount() const override { return count_; }

    /// Append one row's collapsed summary: chain slot, pixel origin and rotation.
    void writeListRow(JsonSink& sink, ListRow row) const override {
        if (row >= count_) { sink.append("{}"); return; }
        const Panel& p = panels_[row];
        sink.appendf("{\"id\":%lu,\"panel\":\"#%u\",\"pos\":\"(%u, %u)\",\"rotation\":\"%s\"}",
                     static_cast<unsigned long>(p.id), static_cast<unsigned>(row + 1),
                     static_cast<unsigned>(p.x), static_cast<unsigned>(p.y),
                     kRotationOptions[p.rotation < kRotationCount ? p.rotation : 0]);
    }

    /// Append one row as flash and state documents store it: stable id, pixel origin and quarter-turn rotation.
    void writeListRowSaved(JsonSink& sink, ListRow row) const override {
        if (row >= count_) { sink.append("{}"); return; }
        const Panel& p = panels_[row];
        sink.appendf("{\"id\":%lu,\"x\":%u,\"y\":%u,\"rotation\":%u}",
                     static_cast<unsigned long>(p.id),
                     static_cast<unsigned>(p.x), static_cast<unsigned>(p.y),
                     static_cast<unsigned>(p.rotation));
    }

    /// Append one row's editable fields: pixel origin `(x, y)` and clockwise rotation.
    void writeListRowDetail(JsonSink& sink, ListRow row) const override {
        if (row >= count_) { sink.append("{}"); return; }
        const Panel& p = panels_[row];
        sink.appendf("{\"fields\":["
                     "{\"name\":\"x\",\"type\":\"uint16\",\"value\":%u,\"min\":0,\"max\":%u},"
                     "{\"name\":\"y\",\"type\":\"uint16\",\"value\":%u,\"min\":0,\"max\":%u},"
                     "{\"name\":\"rotation\",\"type\":\"select\",\"value\":%u,\"optionsRef\":\"rotation\"}"
                     "]}",
                     static_cast<unsigned>(p.x), static_cast<unsigned>(kMaxOffset),
                     static_cast<unsigned>(p.y), static_cast<unsigned>(kMaxOffset),
                     static_cast<unsigned>(p.rotation));
    }

    /// Shared quarter-turn labels referenced by every panel row's `rotation` select.
    void writeListOptionSets(JsonSink& sink) const override {
        sink.append("\"rotation\":[\"0°\",\"90°\",\"180°\",\"270°\"]");
    }

    /// Append a panel, placed right beside the previous panel's wall footprint when one exists.
    bool addListRow(uint32_t& outId) override {
        if (count_ >= kMaxPanels) return false;
        Panel& p = panels_[count_];
        p = Panel{};
        if (count_ > 0) {
            const Panel& prev = panels_[count_ - 1];
            const uint32_t step = (prev.rotation & 1) ? panelHeight : panelWidth;
            const uint32_t nextX = static_cast<uint32_t>(prev.x) + step;
            p.x = static_cast<lengthType>(nextX <= kMaxOffset ? nextX : kMaxOffset);
            p.y = prev.y;
            p.rotation = prev.rotation;
        }
        p.id = nextId_++;
        count_++;
        outId = p.id;
        return true;
    }

    /// Remove one panel by its stable id.
    bool deleteListRow(uint32_t id) override {
        const int idx = indexOf(id);
        if (idx < 0) return false;
        for (uint8_t j = static_cast<uint8_t>(idx); j + 1 < count_; j++) panels_[j] = panels_[j + 1];
        count_--;
        panels_[count_] = Panel{};
        return true;
    }

    /// Move one panel to a new position in the chain without changing its id.
    bool moveListRow(uint32_t id, uint8_t to) override {
        const int i = indexOf(id);
        if (i < 0) return false;
        if (to >= count_) to = static_cast<uint8_t>(count_ - 1);
        const Panel moved = panels_[i];
        if (to > i) for (int j = i; j < to; j++) panels_[j] = panels_[j + 1];
        else        for (int j = i; j > to; j--) panels_[j] = panels_[j - 1];
        panels_[to] = moved;
        return true;
    }

    /// Edit one field (`x`, `y` or `rotation`) of one panel row.
    bool setListRowField(uint32_t id, const char* field, const char* valueJson) override {
        const int i = indexOf(id);
        int v = 0;
        if (i < 0 || !field || !readFieldInt(valueJson, v)) return false;
        if (std::strcmp(field, "x") == 0) return setCoord(panels_[i].x, v);
        if (std::strcmp(field, "y") == 0) return setCoord(panels_[i].y, v);
        if (std::strcmp(field, "rotation") != 0 || v < 0 || v >= kRotationCount) return false;
        panels_[i].rotation = static_cast<uint8_t>(v);
        return true;
    }

    /// Rebuild the panel list from persisted JSON, keeping every row's stable id.
    bool restoreList(const char* json, const char* key) override {
        count_ = 0;
        return mm::json::forEachListElement(json, key,
            [&](const mm::json::JsonDoc& doc, const mm::json::JsonNode* el) {
                if (count_ >= kMaxPanels) return;
                Panel& p = panels_[count_++];
                p = Panel{};
                const int rawId = mm::json::readInt(mm::json::member(doc, el, "id"), 0);
                p.id = rawId > 0 ? static_cast<uint32_t>(rawId) : nextId_++;
                if (p.id >= nextId_) nextId_ = p.id + 1;
                p.x = clampOffset(mm::json::readInt(mm::json::member(doc, el, "x"), 0));
                p.y = clampOffset(mm::json::readInt(mm::json::member(doc, el, "y"), 0));
                const int rot = mm::json::readInt(mm::json::member(doc, el, "rotation"), 0);
                p.rotation = (rot >= 0 && rot < kRotationCount) ? static_cast<uint8_t>(rot) : 0;
            });
    }

private:
    /// One panel's slot in the ribbon: its stable row id, pixel origin on the wall, and clockwise quarter-turn rotation.
    struct Panel {
        uint32_t   id       = 0;   ///< stable handle addressed by list CRUD calls
        lengthType x        = 0;   ///< top-left x on the wall, in pixels
        lengthType y        = 0;   ///< top-left y on the wall, in pixels
        uint8_t    rotation = 0;   ///< 0=0°, 1=90° CW, 2=180°, 3=270° CW
    };

    /// Relay one panel's local lights through its clockwise rotation, pixel offset, wall mirror and outline mask.
    struct Placer {
        LightEmitter* e;   ///< sink receiving rotated wall coordinates
        lengthType w;      ///< native panel width before rotation
        lengthType h;      ///< native panel height before rotation
        lengthType ox;     ///< panel bounding-box left edge on the wall
        lengthType oy;     ///< panel bounding-box top edge on the wall
        uint32_t wallW;    ///< assembled wall width in pixels
        uint32_t wallH;    ///< assembled wall height in pixels
        uint8_t rot;       ///< clockwise quarter-turn rotation (0..3)
        bool mirrorX;      ///< flip final x across `wallW`
        bool mirrorY;      ///< flip final y across `wallH`
        uint8_t shape;     ///< outline mask (kShapeRect, kShapeCircle, kShapeEllipse)
    };

    /// Parse a required whole integer `"value"` from `valueJson`; false when absent, non-integer, or out of range.
    static bool readFieldInt(const char* valueJson, int& out) {
        if (!valueJson) return false;
        mm::json::JsonDoc doc;
        if (!mm::json::parse(valueJson, doc)) return false;
        const mm::json::JsonNode* val = mm::json::member(doc, doc.node(doc.root), "value");
        if (!val || val->type != mm::json::JsonType::Int || val->decimal) return false;
        if (val->intValue < -32768 || val->intValue > 32767) return false;
        out = static_cast<int>(val->intValue);
        return true;
    }

    /// Store `v` into `dst` when it falls inside `[0, kMaxOffset]`, returning false otherwise.
    static bool setCoord(lengthType& dst, int v) {
        if (v < 0 || v > kMaxOffset) return false;
        dst = static_cast<lengthType>(v);
        return true;
    }

    /// Clamp a parsed pixel origin into `[0, kMaxOffset]`.
    static lengthType clampOffset(int v) {
        if (v <= 0) return 0;
        return static_cast<lengthType>(v > kMaxOffset ? kMaxOffset : v);
    }

    /// Bounding width and height of the assembled panels in pixels.
    void wallBounds(uint32_t& outW, uint32_t& outH) const {
        outW = 0;
        outH = 0;
        for (uint8_t i = 0; i < count_; i++) {
            const uint32_t pw = (panels_[i].rotation & 1) ? panelHeight : panelWidth;
            const uint32_t ph = (panels_[i].rotation & 1) ? panelWidth : panelHeight;
            if (panels_[i].x + pw > outW) outW = panels_[i].x + pw;
            if (panels_[i].y + ph > outH) outH = panels_[i].y + ph;
        }
    }

    /// Whether pixel `(wx, wy)` falls inside the active wall outline mask (`wallW` by `wallH`).
    static bool insideShape(uint8_t mask, lengthType wx, lengthType wy, uint32_t wallW, uint32_t wallH) {
        if (mask == kShapeRect || wallW == 0 || wallH == 0) return true;
        const int64_t dx2 = static_cast<int64_t>(wx) * 2 + 1 - static_cast<int64_t>(wallW);
        const int64_t dy2 = static_cast<int64_t>(wy) * 2 + 1 - static_cast<int64_t>(wallH);
        if (mask == kShapeCircle) {
            const int64_t d = static_cast<int64_t>(wallW < wallH ? wallW : wallH);
            return dx2 * dx2 + dy2 * dy2 <= d * d;
        }
        const int64_t ww = static_cast<int64_t>(wallW) * wallW;
        const int64_t hh = static_cast<int64_t>(wallH) * wallH;
        return dx2 * dx2 * hh + dy2 * dy2 * ww <= ww * hh;
    }

    /// Emit one panel's lights into `e` at its wall origin, clockwise rotation, mirror and outline mask.
    void placePanel(LightEmitter& e, const PanelLayout& panel, const Panel& slot, uint32_t wallW, uint32_t wallH) const {
        Placer ctx{&e, panelWidth, panelHeight, slot.x, slot.y, wallW, wallH, slot.rotation, mirrorX, mirrorY, shape};
        panel.placeLights(CoordSink{[](void* c, nrOfLightsType, lengthType lx, lengthType ly, lengthType) {
            auto* p = static_cast<Placer*>(c);
            lengthType rx = lx, ry = ly;
            switch (p->rot & 3) {
                case 1: rx = static_cast<lengthType>(p->h - 1 - ly); ry = lx; break;
                case 2: rx = static_cast<lengthType>(p->w - 1 - lx); ry = static_cast<lengthType>(p->h - 1 - ly); break;
                case 3: rx = ly; ry = static_cast<lengthType>(p->w - 1 - lx); break;
                default: break;
            }
            lengthType wx = static_cast<lengthType>(p->ox + rx);
            lengthType wy = static_cast<lengthType>(p->oy + ry);
            if (p->mirrorX && p->wallW > 0) wx = static_cast<lengthType>(p->wallW - 1 - wx);
            if (p->mirrorY && p->wallH > 0) wy = static_cast<lengthType>(p->wallH - 1 - wy);
            if (insideShape(p->shape, wx, wy, p->wallW, p->wallH)) p->e->addLight(wx, wy, 0);
            else p->e->addGap(wx, wy, 0);
        }, nullptr, &ctx});
    }

    /// Index of the row with stable id `id`, or -1 when absent.
    int indexOf(uint32_t id) const {
        for (uint8_t i = 0; i < count_; i++)
            if (panels_[i].id == id) return i;
        return -1;
    }

    Panel    panels_[kMaxPanels]{};   ///< configured panels, in physical ribbon order
    uint8_t  count_  = 0;             ///< active entries in `panels_`
    uint32_t nextId_ = 1;             ///< next stable row id to hand out
};

} // namespace mm
