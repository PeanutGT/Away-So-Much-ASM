// =============================================================================
//  render.cpp — DrawMap / DrawPanels：地圖、暫存器面板、記憶體視窗
//  只讀 g_state / g_level，不改任何遊戲狀態。
//  目前的像素圖都是用矩形畫的佔位圖；美術做好後可以換成 assets/ 的貼圖。
// =============================================================================
#include "game.h"
#include "ui.h"
#include <cstdio>
#include <cmath>

using namespace ui;

static Vector2 DirVec(int dir) {
    switch (dir & 3) {
    case DIR_UP:    return { 0, -1 };
    case DIR_RIGHT: return { 1, 0 };
    case DIR_DOWN:  return { 0, 1 };
    default:        return { -1, 0 };
    }
}

// 箭頭（輸送帶、機器人面向）
static void Arrow(float cx, float cy, float size, int dir, Color c) {
    Vector2 d = DirVec(dir), n = { -d.y, d.x };
    Vector2 tip = { cx + d.x * size, cy + d.y * size };
    Vector2 b1 = { cx - d.x * size * 0.6f + n.x * size * 0.8f, cy - d.y * size * 0.6f + n.y * size * 0.8f };
    Vector2 b2 = { cx - d.x * size * 0.6f - n.x * size * 0.8f, cy - d.y * size * 0.6f - n.y * size * 0.8f };
    Tri(tip, b1, b2, c);
}

// ---------------------------------------------------------------- 一格
static void DrawTile(uint8_t cell, float x, float y, float s) {
    int type = cell & TILE_TYPE_MASK, param = cell >> 4;
    float m = s * 0.12f;                                  // 內縮
    // 底：電路板
    DrawRectangleRec({ x, y, s, s }, PCB);
    DrawLineEx({ x, y + s * 0.5f }, { x + s, y + s * 0.5f }, 1, PCB_LINE);
    DrawLineEx({ x + s * 0.5f, y }, { x + s * 0.5f, y + s }, 1, PCB_LINE);

    switch (type) {
    case T_WALL: {                                        // 晶片
        DrawRectangleRec({ x + 2, y + 2, s - 4, s - 4 }, { 40, 44, 56, 255 });
        DrawRectangleLinesEx({ x + 2, y + 2, s - 4, s - 4 }, 1, { 70, 76, 96, 255 });
        for (int i = 1; i <= 3; i++) {
            float p = y + s * i / 4.0f;
            DrawRectangleRec({ x, p - 1, 3, 3 }, { 150, 150, 160, 255 });
            DrawRectangleRec({ x + s - 3, p - 1, 3, 3 }, { 150, 150, 160, 255 });
        }
        break;
    }
    case T_BIT:                                           // 資料位元
        DrawPoly({ x + s / 2, y + s / 2 }, 4, s * 0.22f, 45, ACCENT_DEFAULT);   // 格子圖示不跟主題換
        DrawPoly({ x + s / 2, y + s / 2 }, 4, s * 0.12f, 45, WHITE);
        break;
    case T_PACKET:                                        // 封包
        DrawRectangleRec({ x + s * 0.25f, y + s * 0.25f, s * 0.5f, s * 0.5f }, C_ORANGE);
        DrawRectangleRec({ x + s * 0.25f, y + s * 0.45f, s * 0.5f, s * 0.08f }, { 120, 70, 20, 255 });
        break;
    case T_SLOT:                                          // 插槽
        DrawRectangleLinesEx({ x + m, y + m, s - 2 * m, s - 2 * m }, 2, C_YELLOW);
        if (param & 1) DrawRectangleRec({ x + s * 0.25f, y + s * 0.25f, s * 0.5f, s * 0.5f }, C_ORANGE);
        break;
    case T_EXIT: {                                        // CPU 插座
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 200, 160, 40, 255 });
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
            DrawRectangleRec({ x + s * (0.28f + i * 0.18f), y + s * (0.28f + j * 0.18f), 3, 3 }, { 90, 60, 10, 255 });
        break;
    }
    case T_DOOR:                                          // 閘門（關）
        for (int i = 0; i < 4; i++) DrawRectangleRec({ x + m + i * (s - 2 * m) / 4, y + 2, 4, s - 4 }, C_RED);
        break;
    case T_DOOR_OPEN:
        DrawRectangleLinesEx({ x + 2, y + 2, s - 4, s - 4 }, 1, Fade(C_RED, 0.5f));
        break;
    case T_SWITCH:                                        // 跳線開關
        DrawRectangleRec({ x + s * 0.3f, y + s * 0.3f, s * 0.4f, s * 0.4f }, { 60, 60, 70, 255 });
        DrawRectangleRec({ x + s * 0.38f, y + s * 0.2f, s * 0.24f, s * 0.3f }, C_GREEN);
        break;
    case T_LOCK:                                          // 加密閘門
        DrawRectangleRec({ x + 2, y + 2, s - 4, s - 4 }, { 70, 40, 110, 255 });
        DrawCircle((int)(x + s / 2), (int)(y + s * 0.42f), s * 0.12f, C_PURPLE);
        DrawRectangleRec({ x + s * 0.46f, y + s * 0.45f, s * 0.08f, s * 0.25f }, C_PURPLE);
        break;
    case T_ICE:                                           // 無摩擦匯流排
        for (int i = 1; i <= 3; i++) DrawLineEx({ x, y + s * i / 4 }, { x + s, y + s * i / 4 }, 2, { 140, 210, 255, 200 });
        break;
    case T_PORTAL:                                        // 跳躍指標
        DrawRing({ x + s / 2, y + s / 2 }, s * 0.18f, s * 0.32f, 0, 360, 24, C_PURPLE);
        break;
    case T_BELT:                                          // 資料管線
        DrawRectangleRec({ x + 1, y + 1, s - 2, s - 2 }, { 30, 40, 50, 255 });
        Arrow(x + s / 2, y + s / 2, s * 0.25f, param, { 120, 200, 255, 255 });
        break;
    case T_INPUT:
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 30, 120, 70, 255 });
        DrawText("IN", (int)(x + s / 2 - MeasureText("IN", 20) / 2), (int)(y + s / 2 - 10), 20, WHITE);
        break;
    case T_OUTPUT:
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 40, 80, 160, 255 });
        DrawText("OUT", (int)(x + s / 2 - MeasureText("OUT", 10) / 2), (int)(y + s / 2 - 5), 10, WHITE);
        break;
    }
}

static void DrawRobot(float x, float y, float s, int dir, bool holding) {
    float m = s * 0.14f;
    DrawRectangleRounded({ x + m, y + m, s - 2 * m, s - 2 * m }, 0.3f, 6, { 225, 230, 240, 255 });
    DrawRectangleRoundedLinesEx({ x + m, y + m, s - 2 * m, s - 2 * m }, 0.3f, 6, 2, { 90, 100, 120, 255 });
    Vector2 d = DirVec(dir);
    DrawCircleV({ x + s / 2 + d.x * s * 0.18f, y + s / 2 + d.y * s * 0.18f }, s * 0.09f, ACCENT_DEFAULT);
    if (holding) DrawRectangleRec({ x + s * 0.35f, y + s * 0.35f, s * 0.3f, s * 0.3f }, C_ORANGE);
}

static void DrawVirus(float x, float y, float s) {
    Vector2 c = { x + s / 2, y + s / 2 };
    DrawPoly(c, 8, s * 0.32f, (float)GetTime() * 90, C_RED);
    DrawCircleV(c, s * 0.18f, { 120, 20, 30, 255 });
}

// ---------------------------------------------------------------- 地圖面板
void DrawMapPanel(const App& a, Rectangle r) {
    float s = fminf(r.width / MAP_W, r.height / MAP_H);
    float ox = r.x + (r.width - s * MAP_W) / 2, oy = r.y + (r.height - s * MAP_H) / 2;
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
            int i = y * MAP_W + x;
            float px = ox + x * s, py = oy + y * s;
            if (!g_state.seen[i]) { DrawRectangleRec({ px, py, s, s }, { 6, 8, 12, 255 }); continue; }
            DrawTile(g_state.map[i], px, py, s);
        }
    for (int e = 0; e < g_level.nenemies; e++) {
        const Enemy& en = g_state.enemies[e];
        if (en.ealive && g_state.seen[en.ey * MAP_W + en.ex]) DrawVirus(ox + en.ex * s, oy + en.ey * s, s);
    }
    DrawRobot(ox + g_state.rx * s, oy + g_state.ry * s, s, g_state.rdir, g_state.holding);

    // 滑鼠移到格子上：顯示格子名稱和代碼（對應 call Scan 的回傳值）
    Vector2 mp = GetMousePosition();
    int hx = (int)((mp.x - ox) / s), hy = (int)((mp.y - oy) / s);
    if (mp.x >= ox && mp.y >= oy && hx < MAP_W && hy < MAP_H && g_state.seen[hy * MAP_W + hx]) {
        int t = g_state.map[hy * MAP_W + hx] & TILE_TYPE_MASK;
        char tip[64];
        std::snprintf(tip, sizeof tip, "(%d,%d) %s = %d", hx, hy, TileName(t), t);
        DrawRectangleLinesEx({ ox + hx * s, oy + hy * s, s, s }, 2, C_YELLOW);
        int w = MeasureText(tip, FONT) + 12;
        DrawRectangle((int)r.x + 4, (int)(r.y + r.height) - 30, w, 26, Fade(BLACK, 0.75f));
        DrawText(tip, (int)r.x + 10, (int)(r.y + r.height) - 27, FONT, C_YELLOW);
    }
    if (g_state.status == ST_FAULT) DrawRectangleLinesEx(r, 4, C_RED);
    else if (g_state.status == ST_WON) DrawRectangleLinesEx(r, 4, C_GREEN);
    else DrawRectangleLinesEx(r, 2, BORDER);
}

// ---------------------------------------------------------------- 暫存器面板
void DrawRegisterPanel(const App& a, Rectangle r) {
    Panel(r, "REGISTERS / FLAGS");
    const GameState* prev = a.history.empty() ? nullptr : &a.history.back();
    static const int order[8] = { R_AX, R_BX, R_CX, R_DX, R_SI, R_DI, R_BP, R_SP };
    static const char* names[8] = { "AX", "BX", "CX", "DX", "SI", "DI", "BP", "SP" };
    char buf[64];
    for (int i = 0; i < 8; i++) {
        int reg = order[i];
        float x = r.x + 14 + (i % 4) * 128, y = r.y + 36 + (i / 4) * 54;
        uint16_t v = g_state.regs[reg];
        bool changed = prev && prev->regs[reg] != v;
        DrawText(names[i], (int)x, (int)y, FONT, DIM);
        std::snprintf(buf, sizeof buf, "%04X", v);
        DrawText(buf, (int)x + 32, (int)y, FONT, changed ? C_YELLOW : TEXT);
        std::snprintf(buf, sizeof buf, "%d", (int16_t)v);
        DrawText(buf, (int)x + 32, (int)y + 22, FONT, changed ? C_YELLOW : DIM);
    }
    // 旗標
    struct { const char* n; uint16_t bit; } flags[] = { {"CF",F_CF}, {"ZF",F_ZF}, {"SF",F_SF}, {"OF",F_OF}, {"DF",F_DF} };
    for (int i = 0; i < 5; i++) {
        bool on = g_state.vflags & flags[i].bit;
        bool changed = prev && ((prev->vflags ^ g_state.vflags) & flags[i].bit);
        Rectangle b = { r.x + 14 + i * 68, r.y + 150, 58, 30 };
        DrawRectangleRec(b, on ? Color{ 40, 110, 80, 255 } : Color{ 34, 40, 56, 255 });
        DrawRectangleLinesEx(b, 2, changed ? C_YELLOW : BORDER);
        std::snprintf(buf, sizeof buf, "%s %d", flags[i].n, on ? 1 : 0);
        DrawText(buf, (int)b.x + 6, (int)b.y + 5, FONT, on ? WHITE : DIM);
    }
    std::snprintf(buf, sizeof buf, "IP %d   CLK %u / %d   BLOCKS %d", g_state.vip, g_state.clocks,
                  g_level.maxClocks, a.prepared ? g_blockCount : 0);
    DrawText(buf, (int)r.x + 14, (int)r.y + 194, FONT, DIM);

    // 右欄：機器人與 I/O
    float rx = r.x + 530;
    static const char* dirs[4] = { "UP", "RIGHT", "DOWN", "LEFT" };
    DrawLine((int)rx - 14, (int)r.y + 32, (int)rx - 14, (int)(r.y + r.height) - 6, BORDER);
    std::snprintf(buf, sizeof buf, "BOT (%d,%d) %s", g_state.rx, g_state.ry, dirs[g_state.rdir & 3]);
    DrawText(buf, (int)rx, (int)r.y + 36, FONT, TEXT);
    std::snprintf(buf, sizeof buf, "BITS %d", g_state.bitsGot);
    DrawText(buf, (int)rx, (int)r.y + 62, FONT, ACCENT);
    if (g_state.holding) DrawText("PACKET", (int)rx + 80, (int)r.y + 62, FONT, C_ORANGE);
    if (g_level.lflags & LF_BATTERY) {
        std::snprintf(buf, sizeof buf, "BATT %d", g_state.battery);
        DrawText(buf, (int)rx, (int)r.y + 88, FONT, g_state.battery < 5 ? C_RED : C_GREEN);
    }
    if (g_level.ninputs) {
        std::snprintf(buf, sizeof buf, "IN  %d/%d", g_state.inPos, g_level.ninputs);
        DrawText(buf, (int)rx, (int)r.y + 120, FONT, DIM);
    }
    if (g_level.noutputs) {
        std::snprintf(buf, sizeof buf, "OUT %d/%d", g_state.outPos, g_level.noutputs);
        DrawText(buf, (int)rx, (int)r.y + 146, FONT, g_state.outPos == g_level.noutputs ? C_GREEN : DIM);
    }
}

// ---------------------------------------------------------------- 記憶體視窗
void DrawMemoryPanel(App& a, Rectangle r) {
    Panel(r, "MEMORY  (wheel to scroll)");
    const int rowH = 22, visible = (int)((r.height - 34) / rowH);
    const int totalRows = MEM_SIZE / 16;
    if (ui::Hover(r)) a.memScroll -= (int)GetMouseWheelMove() * 2;
    if (a.memScroll < 0) a.memScroll = 0;
    if (a.memScroll > totalRows - visible) a.memScroll = totalRows - visible;

    // 右上角：跳到 .data / 堆疊
    if (Button({ r.x + r.width - 150, r.y + 2, 70, 22 }, "DATA")) a.memScroll = 0;
    if (Button({ r.x + r.width - 76, r.y + 2, 70, 22 }, "STACK"))
        a.memScroll = g_state.regs[R_SP] / 16 - visible / 2;

    int sp = g_state.regs[R_SP];
    char buf[16];
    float cellW = (r.width - 70) / 16;
    for (int row = 0; row < visible; row++) {
        int addrRow = (a.memScroll + row) * 16;
        if (addrRow >= MEM_SIZE) break;
        float y = r.y + 32 + row * rowH;
        std::snprintf(buf, sizeof buf, "%04X", addrRow);
        DrawText(buf, (int)r.x + 8, (int)y, FONT, DIM);
        for (int c = 0; c < 16; c++) {
            int addr = addrRow + c;
            float x = r.x + 64 + c * cellW;
            Color col = addr < g_dataEnd ? TEXT : (addr >= sp ? ACCENT_DEFAULT : Color{ 80, 90, 115, 255 });
            bool written = g_state.lastAddr != 0xFFFF && addr >= g_state.lastAddr &&
                           addr < g_state.lastAddr + g_state.lastSize;
            if (written) DrawRectangleRec({ x - 2, y - 1, cellW - 2, rowH - 2 }, { 120, 100, 20, 255 });
            if (addr == sp && sp < MEM_SIZE) DrawRectangleLinesEx({ x - 2, y - 1, cellW * 2 - 2, rowH - 2 }, 1, ACCENT);
            std::snprintf(buf, sizeof buf, "%02X", g_state.mem[addr]);
            DrawText(buf, (int)x, (int)y, FONT, written ? WHITE : col);
        }
    }
    // 滑鼠在 .data 變數上：顯示變數名稱
    Vector2 mp = GetMousePosition();
    if (mp.x > r.x + 64 && mp.y > r.y + 32 && ui::Hover(r)) {
        int c = (int)((mp.x - r.x - 64) / cellW), row = (int)((mp.y - r.y - 32) / rowH);
        int addr = (a.memScroll + row) * 16 + c;
        for (const auto& d : a.prog.data) {
            int start = d.decl.vaddr, end = start + d.decl.vcount * d.decl.vsize;
            if (a.prepared && addr >= start && addr < end && c < 16) {
                std::snprintf(buf, sizeof buf, "@%04X", start);
                std::string tip = d.name + " " + buf;
                int w = MeasureText(tip.c_str(), FONT) + 12;
                DrawRectangle((int)mp.x + 12, (int)mp.y - 28, w, 26, Fade(BLACK, 0.8f));
                DrawText(tip.c_str(), (int)mp.x + 18, (int)mp.y - 25, FONT, C_YELLOW);
            }
        }
    }
}
