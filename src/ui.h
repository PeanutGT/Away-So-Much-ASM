// ui.h — 小型 immediate-mode UI：配色、面板、按鈕、文字
#pragma once
#include "raylib.h"
#include <cmath>
#include <string>
#include <vector>

namespace ui {

// ---- 配色（電腦內部：深藍底、電路板綠、青色強調）----
// 注意：raylib.h 已經用 #define 定義了 YELLOW / RED / GREEN / ORANGE / PURPLE 等顏色，
// 所以我們自己的顏色要加 C_ 前綴，不然會被巨集展開成奇怪的東西。
constexpr Color BG       = {  14,  18,  28, 255 };
constexpr Color PANEL    = {  22,  28,  42, 255 };
constexpr Color PANEL_HI = {  30,  38,  58, 255 };
constexpr Color BORDER   = {  48,  62,  92, 255 };
constexpr Color TEXT     = { 216, 224, 240, 255 };
constexpr Color DIM      = { 115, 130, 160, 255 };
constexpr Color ACCENT   = {  79, 209, 255, 255 };
constexpr Color C_YELLOW   = { 255, 215,  90, 255 };
constexpr Color C_RED      = { 255,  90,  90, 255 };
constexpr Color C_GREEN    = {  90, 230, 140, 255 };
constexpr Color C_ORANGE   = { 255, 160,  60, 255 };
constexpr Color C_PURPLE   = { 180, 120, 255, 255 };
constexpr Color PCB      = {  12,  58,  44, 255 };
constexpr Color PCB_LINE = {  22,  84,  62, 255 };

constexpr int FONT = 20;          // 預設字型 10px 的整數倍才會清楚

inline void Panel(Rectangle r, const char* title) {
    DrawRectangleRec(r, PANEL);
    DrawRectangleLinesEx(r, 2, BORDER);
    if (title) {
        DrawRectangle((int)r.x, (int)r.y, (int)r.width, 26, PANEL_HI);
        DrawText(title, (int)r.x + 10, (int)r.y + 4, FONT, DIM);
    }
}

inline bool Hover(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }

// 按鈕：放開滑鼠時回傳 true
inline bool Button(Rectangle r, const char* label, bool enabled = true, bool active = false) {
    bool hover = enabled && Hover(r);
    Color bg = !enabled ? Color{ 30, 34, 44, 255 } : active ? Color{ 40, 90, 120, 255 }
             : hover ? Color{ 52, 66, 98, 255 } : Color{ 36, 46, 70, 255 };
    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 2, hover ? ACCENT : BORDER);
    int w = MeasureText(label, FONT);
    DrawText(label, (int)(r.x + (r.width - w) / 2), (int)(r.y + (r.height - FONT) / 2), FONT,
             enabled ? TEXT : DIM);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

inline void TextCentered(const char* text, int cx, int y, int size, Color c) {
    DrawText(text, cx - MeasureText(text, size) / 2, y, size, c);
}

// 依寬度把一段英文斷成好幾行（以空白為界）
inline std::vector<std::string> WrapText(const std::string& text, int maxWidth, int size) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush = [&]() {
        if (word.empty()) return;
        std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && MeasureText(tryLine.c_str(), size) > maxWidth) { lines.push_back(line); line = word; }
        else line = tryLine;
        word.clear();
    };
    for (char c : text) {
        if (c == ' ') flush();
        else word += c;
    }
    flush();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// 三角形：raylib 只畫逆時針的那一面，兩個方向都畫就不用管頂點順序
inline void Tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    DrawTriangle(a, b, c, col);
    DrawTriangle(a, c, b, col);
}

// 五角星（評分用）
inline void Star(Vector2 c, float r, bool filled) {
    Vector2 p[10];
    for (int i = 0; i < 10; i++) {
        float ang = -PI / 2 + i * PI / 5;
        float rr = (i % 2 == 0) ? r : r * 0.45f;
        p[i] = { c.x + rr * cosf(ang), c.y + rr * sinf(ang) };
    }
    Color col = filled ? C_YELLOW : Color{ 60, 66, 84, 255 };
    for (int i = 0; i < 10; i++) Tri(c, p[(i + 1) % 10], p[i], col);
}

// 系列主色（series.txt 的 color:，0xRRGGBB）
inline Color SeriesColor(unsigned rgb) {
    return { (unsigned char)(rgb >> 16), (unsigned char)(rgb >> 8), (unsigned char)rgb, 255 };
}

} // namespace ui
