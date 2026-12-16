// =============================================================================
//  worldmap.cpp — 世界地圖畫面：電路板、銅線、節點、CodeBot 走路、通電動畫、資訊列
//  讀檔、解鎖、找路在 mapdata.cpp
// =============================================================================
#include "worldmap.h"
#include "game.h"
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <string>

static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };

// ---------------------------------------------------------------- 畫面
static const Rectangle MAP_AREA = { 20, 76, SCREEN_W - 40.0f, 560 };
static const Rectangle INFO_BAR = { 20, 646, SCREEN_W - 40.0f, 112 };
constexpr float TILE = 40;               // 31 × 13 的地圖剛好放得下；更大的地圖鏡頭會跟著 CodeBot
constexpr float WALK_SPEED = 9;             // 每秒幾格

static Color Darken(Color c, float k) { return { (unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255 }; }

void MapOnEnterLevel(App& a, int level) {
    if (a.set.map == nullptr || level < 0 || level >= (int)a.world.levelNode.size() || a.world.levelNode[level] < 0) return;
    const MapNode& n = a.world.nodes[a.world.levelNode[level]];
    a.progress.atX = n.x;
    a.progress.atY = n.y;
    a.view.sync = true;
    a.view.path.clear();
}

// 這段走廊沿著方向 d 一直走，走到節點、岔路或盡頭就停（按一下方向鍵 = 走到下一個節點）
static std::vector<std::pair<int, int>> Corridor(const WorldMap& m, const MapState& s, int x, int y, int d) {
    std::vector<std::pair<int, int>> out;
    int px = x, py = y;
    x += DX[d]; y += DY[d];
    while (MapWalkable(m, s, x, y) && out.size() < 200) {
        out.push_back({ x, y });
        if (m.NodeAt(x, y) >= 0) break;
        int next = -1, count = 0;
        for (int k = 0; k < 4; k++) {
            int nx = x + DX[k], ny = y + DY[k];
            if (nx == px && ny == py) continue;
            if (MapWalkable(m, s, nx, ny)) { next = k; count++; }
        }
        if (count != 1) break;                          // 岔路或盡頭
        px = x; py = y;
        x += DX[next]; y += DY[next];
    }
    return out;
}

static void DrawCopperCell(const WorldMap& m, int x, int y, Vector2 c, float s, Color col, float width) {
    // 從格子中心往每個相連的方向畫半段，相鄰兩格的半段接起來就是一條線
    for (int d = 0; d < 4; d++) {
        int nx = x + DX[d], ny = y + DY[d];
        if (!m.Copper(nx, ny) && m.NodeAt(nx, ny) < 0) continue;
        Vector2 e = { c.x + DX[d] * s / 2, c.y + DY[d] * s / 2 };
        DrawLineEx(c, e, width, col);
    }
    DrawCircleV(c, width / 2, col);
}

static std::string NewItemsText(const LevelInfo& lv) {
    std::string s;
    for (auto& it : lv.newItems) s += (s.empty() ? "" : "  ") + it;
    if (s.empty()) s = "(none - use what you know)";
    if (!lv.banned.empty()) {                       // ban:：這關故障的東西
        s += "    Broken:";
        for (auto& b : lv.banned) s += " " + b;
    }
    return s;
}

void DrawWorldMap(App& a, bool menuBlocks) {
    WorldMap& m = a.world;
    MapView& v = a.view;
    MapState st = ComputeMapState(m, a.set, a.progress);
    float dt = GetFrameTime();

    // ---- 位置：第一次或剛從關卡回來，放到存檔記的位置（不能站就回起點）----
    bool snapCamera = v.sync || !v.inited;
    if (v.sync || !v.inited) {
        int x = a.progress.atX, y = a.progress.atY;
        if (!MapWalkable(m, st, x, y)) { x = m.nodes[m.start].x; y = m.nodes[m.start].y; }
        v.cx = x; v.cy = y; v.px = (float)x; v.py = (float)y;
        v.path.clear();
        v.sync = false;
    }
    // ---- 通電動畫：跟上次比，新亮的銅線從原本就開放的那一端開始亮 ----
    if (!v.inited || v.litPrev.size() != st.lit.size()) {
        v.litPrev = st.lit;
        v.anim.assign(st.lit.size(), -1);
        v.animFrom.assign(st.lit.size(), -1);
        v.inited = true;
    }
    int newly = 0;
    for (size_t e = 0; e < st.lit.size(); e++) if (st.lit[e] && !v.litPrev[e]) newly++;
    for (size_t e = 0; e < st.lit.size(); e++) {
        if (st.lit[e] && !v.litPrev[e] && newly <= 8) {      // F12 一次全開就不播
            v.anim[e] = 0;
            const MapEdge& ed = m.edges[e];
            bool aWasOpen = false;
            for (int o : m.nodes[ed.a].edges) if (v.litPrev[o]) aWasOpen = true;
            v.animFrom[e] = aWasOpen || ed.a == m.start ? ed.a : ed.b;
        }
        if (v.anim[e] >= 0) { v.anim[e] += dt / 0.5f; if (v.anim[e] >= 1) v.anim[e] = -1; }
    }
    v.litPrev = st.lit;

    // ---- 走路 ----
    bool moving = !v.path.empty();
    if (moving) {
        float tx = (float)v.path.front().first, ty = (float)v.path.front().second;
        float dx = tx - v.px, dy = ty - v.py, dist = std::sqrt(dx * dx + dy * dy), step = WALK_SPEED * dt;
        if (dist <= step) {
            v.px = tx; v.py = ty; v.cx = (int)tx; v.cy = (int)ty;
            v.path.erase(v.path.begin());
            if (!MapWalkable(m, st, v.cx, v.cy)) v.path.clear();
        } else { v.px += dx / dist * step; v.py += dy / dist * step; }
    }
    int here = m.NodeAt(v.cx, v.cy);
    // 第一次走到某個系列的關卡：播那個系列的標題過場（cutscene.cpp，看過就不再自動播）
    if (moving && v.path.empty() && here >= 0 && m.nodes[here].kind == MN_LEVEL && st.open[here])
        MaybeSeriesIntro(a, m.nodes[here].series);

    // ---- 鏡頭：跟著 CodeBot；M = 縮小看全圖 ----
    float s = TILE;
    if (v.zoom) s = std::min(MAP_AREA.width / m.w, MAP_AREA.height / m.h);
    float mapW = m.w * s, mapH = m.h * s;
    float wantX = mapW <= MAP_AREA.width ? (mapW - MAP_AREA.width) / 2 : std::clamp((v.px + 0.5f) * s - MAP_AREA.width / 2, 0.0f, mapW - MAP_AREA.width);
    float wantY = mapH <= MAP_AREA.height ? (mapH - MAP_AREA.height) / 2 : std::clamp((v.py + 0.5f) * s - MAP_AREA.height / 2, 0.0f, mapH - MAP_AREA.height);
    if (v.zoom || snapCamera) { v.camX = wantX; v.camY = wantY; }
    v.camX += (wantX - v.camX) * std::min(1.0f, dt * 8);
    v.camY += (wantY - v.camY) * std::min(1.0f, dt * 8);
    float ox = MAP_AREA.x - v.camX, oy = MAP_AREA.y - v.camY;
    auto cellCenter = [&](float x, float y) { return Vector2{ ox + (x + 0.5f) * s, oy + (y + 0.5f) * s }; };

    // ---- 電路板 ----
    DrawRectangleRec(MAP_AREA, ui::PCB);
    BeginScissorMode((int)MAP_AREA.x, (int)MAP_AREA.y, (int)MAP_AREA.width, (int)MAP_AREA.height);
    for (float gx = std::fmod(ox - MAP_AREA.x, s); gx < MAP_AREA.width; gx += s)
        for (float gy = std::fmod(oy - MAP_AREA.y, s); gy < MAP_AREA.height; gy += s)
            DrawCircleV({ MAP_AREA.x + gx + s / 2, MAP_AREA.y + gy + s / 2 }, 1.5f, ui::PCB_LINE);

    // hidden: yes 的系列（彩蛋）：還沒開放的關卡節點，和只通到這些節點的銅線，都不畫
    std::vector<bool> secret(m.nodes.size(), false);
    for (size_t i = 0; i < m.nodes.size(); i++)
        secret[i] = m.nodes[i].kind == MN_LEVEL && !st.open[i] && a.set.series[a.set.levels[m.nodes[i].level].series].hidden;
    auto secretCell = [&](int x, int y) {
        const auto& es = m.cellEdges[(size_t)y * m.w + x];
        if (es.empty()) return false;
        for (int e : es) if (!secret[m.edges[e].a] && !secret[m.edges[e].b]) return false;
        return true;
    };

    // 銅線：先畫暗的，再畫亮的（動畫中的只亮一部分）
    Color dark = Darken(ui::PCB_LINE, 1.6f);
    for (int y = 0; y < m.h; y++)
        for (int x = 0; x < m.w; x++)
            if (m.Copper(x, y) && !secretCell(x, y)) DrawCopperCell(m, x, y, cellCenter((float)x, (float)y), s, dark, s * 0.08f);
    for (size_t e = 0; e < m.edges.size(); e++) {
        if (!st.lit[e]) continue;
        const MapEdge& ed = m.edges[e];
        Color col = ui::SeriesColor(ed.color);
        int len = (int)ed.cells.size();
        for (int i = 0; i < len; i++) {
            int k = v.animFrom[e] == ed.b ? len - 1 - i : i;       // 動畫從哪一端開始
            if (v.anim[e] >= 0 && (i + 1) > v.anim[e] * (len + 1)) continue;
            auto c = ed.cells[k];
            Vector2 cc = cellCenter((float)c.first, (float)c.second);
            DrawCopperCell(m, c.first, c.second, cc, s, Fade(col, 0.25f), s * 0.3f);   // 光暈
            DrawCopperCell(m, c.first, c.second, cc, s, col, s * 0.14f);
        }
    }

    // 節點
    int hover = -1;
    for (int i = 0; i < (int)m.nodes.size(); i++) {
        const MapNode& nd = m.nodes[i];
        if (secret[i]) continue;
        Vector2 c = cellCenter((float)nd.x, (float)nd.y);
        Rectangle r = { c.x - s * 0.43f, c.y - s * 0.43f, s * 0.86f, s * 0.86f };
        if (!menuBlocks && CheckCollisionPointRec(GetMousePosition(), MAP_AREA) && ui::Hover(r)) hover = i;
        bool open = st.open[i];
        unsigned rgb = nd.series >= 0 ? a.set.series[nd.series].color : a.set.series[0].color;
        Color col = ui::SeriesColor(rgb);
        int fs = s >= 40 ? ui::FONT : 10;
        if (nd.kind == MN_JUNCTION) {
            DrawCircleV(c, s * 0.24f, open ? col : ui::BORDER);
            DrawCircleV(c, s * 0.12f, ui::PCB);
        } else if (nd.kind == MN_GATE) {
            Vector2 pts[4] = { { c.x, c.y - s * 0.46f }, { c.x + s * 0.46f, c.y }, { c.x, c.y + s * 0.46f }, { c.x - s * 0.46f, c.y } };
            DrawTriangle(pts[0], pts[3], pts[2], open ? Darken(col, 0.5f) : ui::PANEL);
            DrawTriangle(pts[0], pts[2], pts[1], open ? Darken(col, 0.5f) : ui::PANEL);
            for (int k = 0; k < 4; k++) DrawLineEx(pts[k], pts[(k + 1) % 4], 2, open ? col : ui::BORDER);
            const char* t = open ? "ASM" : "?";
            DrawText(t, (int)(c.x - MeasureText(t, 10) / 2), (int)c.y - 5, 10, open ? ui::TEXT : ui::DIM);
        } else if (nd.kind == MN_SOON) {
            for (float d = 0; d < r.width; d += 8) {                // 虛線框
                float len = std::min(4.0f, r.width - d);
                DrawRectangleRec({ r.x + d, r.y, len, 2 }, open ? col : ui::BORDER);
                DrawRectangleRec({ r.x + d, r.y + r.height - 2, len, 2 }, open ? col : ui::BORDER);
                DrawRectangleRec({ r.x, r.y + d, 2, len }, open ? col : ui::BORDER);
                DrawRectangleRec({ r.x + r.width - 2, r.y + d, 2, len }, open ? col : ui::BORDER);
            }
            ui::TextCentered("+", (int)c.x, (int)c.y - fs / 2, fs, open ? col : ui::DIM);
        } else {
            const LevelInfo& lv = a.set.levels[nd.level];
            int stars = a.progress.Stars(lv.id);
            if (stars > 0) {
                DrawRectangleRounded(r, 0.2f, 6, col);
                ui::TextCentered(lv.code.c_str(), (int)c.x, (int)(r.y + s * 0.08f), fs, ui::BG);
                if (s >= 40)
                    for (int k = 0; k < 3; k++) ui::Star({ c.x - s * 0.24f + k * s * 0.24f, r.y + r.height - s * 0.17f }, s * 0.09f, k < stars);
            } else if (open) {
                DrawRectangleRounded(r, 0.2f, 6, ui::PANEL);
                DrawRectangleRoundedLinesEx(r, 0.2f, 6, 3, col);
                ui::TextCentered(lv.code.c_str(), (int)c.x, (int)c.y - fs / 2, fs, col);
            } else {
                DrawRectangleRounded(r, 0.2f, 6, ui::PANEL);
                DrawRectangleRoundedLinesEx(r, 0.2f, 6, 2, ui::BORDER);
                ui::TextCentered("?", (int)c.x, (int)c.y - fs / 2, fs, ui::DIM);
            }
        }
        if (i == hover && open) DrawRectangleRoundedLinesEx({ r.x - 4, r.y - 4, r.width + 8, r.height + 8 }, 0.2f, 6, 2, ui::TEXT);
    }

    // CodeBot（站在節點上時縮小一點，看得到節點的外框）
    {
        Vector2 c = cellCenter(v.px, v.py);
        bool onNode = here >= 0 && v.path.empty();
        float bs = s * (onNode ? 0.5f : 0.62f);
        float lift = onNode ? s * 0.68f : 0;                    // 站在節點上：站到節點上面，不蓋住編號
        if (c.y - lift - bs / 2 < MAP_AREA.y) lift = -lift;     // 最上面一排：改站到節點下面
        Rectangle b = { c.x - bs / 2, c.y - bs / 2 - lift, bs, bs };
        DrawRectangleRounded(b, 0.3f, 6, { 225, 230, 240, 255 });
        DrawRectangleRoundedLinesEx(b, 0.3f, 6, 2, { 90, 100, 120, 255 });
        DrawCircleV({ b.x + bs * 0.68f, b.y + bs / 2 }, bs * 0.13f, ui::ACCENT);
    }
    EndScissorMode();
    DrawRectangleLinesEx(MAP_AREA, 2, ui::BORDER);

    // ---- 下方資訊列：滑鼠指著的節點，沒有就是 CodeBot 站的節點 ----
    int info = hover >= 0 ? hover : here;
    DrawRectangleRec(INFO_BAR, ui::PANEL);
    DrawRectangleLinesEx(INFO_BAR, 2, ui::BORDER);
    int ix = (int)INFO_BAR.x + 20, iy = (int)INFO_BAR.y + 14;
    if (info < 0) {
        DrawText("Walk along the copper lines to a level.", ix, iy + 30, ui::FONT, ui::DIM);
    } else {
        const MapNode& nd = m.nodes[info];
        bool open = st.open[info];
        if (nd.kind == MN_LEVEL) {
            const LevelInfo& lv = a.set.levels[nd.level];
            const SeriesInfo& ser = a.set.series[lv.series];
            Color col = ui::SeriesColor(ser.color);
            DrawText(ser.title.c_str(), ix, iy, ui::FONT, col);
            if (open) {
                std::string head = lv.code + "  " + ui::Tr(lv.title);
                DrawText(head.c_str(), ix, iy + 28, 30, ui::TEXT);
                int stars = a.progress.Stars(lv.id);
                for (int k = 0; k < 3; k++) ui::Star({ (float)ix + MeasureText(head.c_str(), 30) + 30 + k * 30, (float)iy + 42 }, 11, k < stars);
                std::string nw = "New: " + NewItemsText(lv);
                DrawText(nw.c_str(), ix, iy + 70, ui::FONT, ui::C_YELLOW);
                if (info == here && v.path.empty()) {
                    const char* go = "ENTER: play";
                    DrawText(go, (int)(INFO_BAR.x + INFO_BAR.width) - 20 - MeasureText(go, 30), iy + 28, 30, col);
                }
            } else {
                DrawText("?  Locked", ix, iy + 28, 30, ui::DIM);
                DrawText("Clear a level next to it first.", ix, iy + 70, ui::FONT, ui::DIM);
            }
        } else if (nd.kind == MN_JUNCTION) {
            DrawText("JUNCTION", ix, iy, ui::FONT, ui::ACCENT);
            DrawText(open ? "The bus splits here. Pick a series." : "Finish the boot sequence to power this up.", ix, iy + 34, ui::FONT, open ? ui::TEXT : ui::DIM);
        } else if (nd.kind == MN_GATE) {
            DrawText("GATE", ix, iy, ui::FONT, ui::ACCENT);
            std::string need = "Clear every level of";
            for (size_t k = 0; k < nd.gate.size(); k++) need += (k ? (k + 1 == nd.gate.size() ? " and " : ", ") : " ") + a.set.series[nd.gate[k]].id;
            DrawText(open ? "The gate is open. Something is waiting beyond it." : need.c_str(), ix, iy + 34, ui::FONT, open ? ui::TEXT : ui::DIM);
        } else {
            const SeriesInfo& ser = a.set.series[nd.series];
            DrawText(ser.title.c_str(), ix, iy, ui::FONT, ui::SeriesColor(ser.color));
            DrawText("More levels coming soon", ix, iy + 34, 30, ui::DIM);
        }
    }

    // ---- 輸入 ----
    if (menuBlocks) return;
    if (IsKeyPressed(KEY_M)) v.zoom = !v.zoom;
    if (IsKeyPressed(KEY_I) && here >= 0 && m.nodes[here].series >= 0 && st.open[here]) {   // I：重看這個系列的過場
        OpenSeriesIntro(a, m.nodes[here].series);
        return;
    }
    if (v.path.empty()) {
        int dir = -1;
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) dir = 0;
        else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) dir = 1;
        else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) dir = 2;
        else if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) dir = 3;
        if (dir >= 0) v.path = Corridor(m, st, v.cx, v.cy, dir);
    }
    auto play = [&](int node) {
        a.progress.atX = m.nodes[node].x;
        a.progress.atY = m.nodes[node].y;
        if (!a.noSave) SaveProgress(PROGRESS_PATH, a.progress);
        EnterLevel(a, m.nodes[node].level);
    };
    if (hover >= 0 && st.open[hover] && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        if (hover == here && v.path.empty()) { if (m.nodes[hover].kind == MN_LEVEL) play(hover); }
        else v.path = MapPath(m, st, v.cx, v.cy, m.nodes[hover].x, m.nodes[hover].y);
        return;
    }
    if (IsKeyPressed(KEY_ENTER) && v.path.empty() && here >= 0 && st.open[here] && m.nodes[here].kind == MN_LEVEL) play(here);
}
