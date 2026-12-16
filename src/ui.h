// ui.h — 小型 immediate-mode UI：配色、面板、按鈕、文字
#pragma once
#include "raylib.h"
#include "lang.h"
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
constexpr Color C_YELLOW   = { 255, 215,  90, 255 };
constexpr Color C_RED      = { 255,  90,  90, 255 };
constexpr Color C_GREEN    = {  90, 230, 140, 255 };
constexpr Color C_ORANGE   = { 255, 160,  60, 255 };
constexpr Color C_PURPLE   = { 180, 120, 255, 255 };

// ---- 目前主題（docs/系列分支計畫.md 第 6 節）----
// 只有強調色、地圖底色、電路線會跟著系列換；進關卡時依系列切換（SetTheme），
// 標題和選關畫面用預設（ResetTheme）。格子圖示、紅黃綠的狀態色固定不換，用 *_DEFAULT。
constexpr Color ACCENT_DEFAULT   = {  79, 209, 255, 255 };
constexpr Color PCB_DEFAULT      = {  12,  58,  44, 255 };
constexpr Color PCB_LINE_DEFAULT = {  22,  84,  62, 255 };
constexpr unsigned THEME_DEFAULT_RGB = 0x4FD1FF;   // 主幹的 color:，用原本的配色
inline Color ACCENT   = ACCENT_DEFAULT;
inline Color PCB      = PCB_DEFAULT;
inline Color PCB_LINE = PCB_LINE_DEFAULT;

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

// 依寬度把一段文字斷成好幾行：英文以空白為界；中文（翻譯後有中文字）一個字一個字斷
inline std::vector<std::string> WrapText(const std::string& src, int maxWidth, int size) {
    std::vector<std::string> lines;
    std::string text = Tr(src);
    if (HasWide(text)) {
        std::string line;
        for (size_t i = 0; i < text.size();) {
            size_t n = 1;                                           // 這個字的 UTF-8 長度
            unsigned char c = (unsigned char)text[i];
            if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
            std::string ch = text.substr(i, n);
            i += n;
            if (line.empty() && ch == " ") continue;
            std::string tryLine = line + ch;
            if (!line.empty() && MeasureText(tryLine.c_str(), size) > maxWidth) { lines.push_back(line); line = ch == " " ? "" : ch; }
            else line = tryLine;
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }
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

// 從系列主色推出主題：強調色 = 原色，底色 = 調暗到 20%，線 = 35%。
// 主幹的顏色（4FD1FF）維持原本的綠色電路板
inline void ResetTheme() { ACCENT = ACCENT_DEFAULT; PCB = PCB_DEFAULT; PCB_LINE = PCB_LINE_DEFAULT; }
inline void SetTheme(unsigned rgb) {
    if (rgb == THEME_DEFAULT_RGB) { ResetTheme(); return; }
    Color c = SeriesColor(rgb);
    auto scale = [&](float k) { return Color{ (unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255 }; };
    ACCENT = c;
    PCB = scale(0.20f);
    PCB_LINE = scale(0.35f);
}

} // namespace ui
