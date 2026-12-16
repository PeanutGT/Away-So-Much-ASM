// =============================================================================
//  leveledit.cpp — 遊戲內關卡編輯器
//
//  自訂關卡清單（側邊選單 → Custom Levels）按 New Level 或某一關的 Edit 進來：
//    - 左邊畫地圖：左鍵用目前的筆刷畫、右鍵擦成地板；機器人 @ 只會有一個
//    - 右邊：筆刷、標題、說明、過關條件、輸入 / 輸出、星星門檻、地圖大小、機器人朝向
//    - Save（Ctrl+S）存成 levels/custom/<標題>.txt 並重新讀關卡，讀不進來會顯示錯誤
//    - Test 存檔後直接進關卡試玩，離開關卡回到編輯器
//  編輯器不管的欄位（hint、badge、variant: …）原樣保留；deco: 因為牆可能改了，存檔時拿掉。
// =============================================================================
#include "game.h"
#include "ui.h"
#include "util.h"
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

struct Brush { char c; const char* name; };
const Brush kBrushes[] = {
    { '#', "Wall" },    { '.', "Floor" },   { '@', "Robot" },
    { 'E', "Exit" },    { '*', "Bit" },     { 'I', "Input" },
    { 'U', "Output" },  { 'P', "Packet" },  { 'S', "Slot" },
    { 'D', "Door" },    { 'd', "Open door" },{ 'W', "Switch" },
    { 'L', "Lock" },    { 'H', "Mem gate" },{ '~', "Ice" },
    { 'O', "Portal" },  { '^', "Belt up" }, { '>', "Belt right" },
    { 'v', "Belt down" },{ '<', "Belt left" },{ 'X', "Virus >" },
    { 'Y', "Virus v" },
};
const char* kDirNames[4] = { "up", "right", "down", "left" };
constexpr int MIN_W = 5, MIN_H = 5;
const Rectangle kGrid = { 20, 70, 840, 620 };

std::string TrimS(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// 「key:」開頭的行（跟 level.cpp 的區塊結尾一樣：英文字母 + 冒號）
bool KeyOf(const std::string& line, std::string& key, std::string& val) {
    std::string t = TrimS(line);
    size_t k = 0;
    while (k < t.size() && std::isalpha((unsigned char)t[k])) k++;
    if (k == 0 || k >= t.size() || t[k] != ':') return false;
    key = t.substr(0, k);
    for (auto& ch : key) ch = (char)std::tolower((unsigned char)ch);
    val = TrimS(t.substr(k + 1));
    return true;
}

void NewLevel(LevelEditor& e) {
    e = LevelEditor{};
    e.rows.assign(9, std::string(14, '#'));
    for (int y = 1; y < 8; y++) for (int x = 1; x < 13; x++) e.rows[y][x] = '.';
    e.rows[4][2] = '@';
    e.rows[4][11] = 'E';
    e.title = "My Level";
    e.text = "Reach E.";
    e.starBlocks = "6";
    e.starClocks = "20";
    e.msg = "New level. Paint with the left button, erase with the right.";
}

bool LoadIntoEditor(LevelEditor& e, const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    e = LevelEditor{};
    e.path = path;
    e.goal = 0;
    std::vector<std::string> lines;
    for (std::string l; std::getline(f, l);) { if (!l.empty() && l.back() == '\r') l.pop_back(); lines.push_back(l); }
    for (size_t i = 0; i < lines.size(); i++) {
        std::string key, val;
        if (!KeyOf(lines[i], key, val)) continue;              // 註解、空行
        auto block = [&](std::vector<std::string>* out) {      // 讀到空行或下一個 key:
            size_t j = i + 1;
            std::string k2, v2;
            while (j < lines.size() && !TrimS(lines[j]).empty() && !KeyOf(lines[j], k2, v2)) {
                if (out) out->push_back(lines[j]);
                j++;
            }
            i = j - 1;
        };
        if (key == "map") { e.rows.clear(); block(&e.rows); continue; }
        if (key == "deco") { block(nullptr); continue; }
        if (key == "params" || key == "variant") {              // 從這裡到檔尾原樣保留
            for (size_t j = i; j < lines.size(); j++) e.tail.push_back(lines[j]);
            break;
        }
        size_t hash = val.find(" #");
        std::string v = (key == "text" || hash == std::string::npos) ? val : TrimS(val.substr(0, hash));
        if (key == "title") e.title = v;
        else if (key == "text") e.text = v;
        else if (key == "input") e.input = v;
        else if (key == "output") e.output = v;
        else if (key == "dir") { for (int d = 0; d < 4; d++) if (v == kDirNames[d]) e.dir = d; }
        else if (key == "stars") {
            std::istringstream ss(v);
            ss >> e.starBlocks >> e.starClocks;
        }
        else if (key == "goal") {
            std::istringstream ss(v);
            for (std::string w; ss >> w;) {
                if (w == "exit") e.goal |= GOAL_AT_EXIT;
                else if (w == "bits") e.goal |= GOAL_ALL_BITS;
                else if (w == "packets") e.goal |= GOAL_ALL_PACKETS;
                else if (w == "output") e.goal |= GOAL_ALL_OUTPUT;
                else if (w == "mem") e.goal |= GOAL_MEM;
            }
        }
        else e.keep.push_back(lines[i]);
    }
    if (e.rows.empty()) e.rows.assign(9, std::string(14, '#'));
    size_t w = 0;
    for (auto& r : e.rows) w = std::max(w, r.size());
    for (auto& r : e.rows) r.resize(w, '#');
    return true;
}

std::string Slug(const std::string& title) {
    std::string s;
    for (char c : title) {
        if (std::isalnum((unsigned char)c)) s += (char)std::tolower((unsigned char)c);
        else if (!s.empty() && s.back() != '-') s += '-';
    }
    while (!s.empty() && s.back() == '-') s.pop_back();
    return s.empty() ? "level" : s;
}

std::string FileName(const std::string& path) {
    size_t k = path.find_last_of("/\\");
    return k == std::string::npos ? path : path.substr(k + 1);
}

bool SaveEditor(LevelEditor& e) {
    if (e.path.empty()) {                                       // 新關卡：用標題當檔名，不蓋掉別人
        std::string base = "levels/custom/" + Slug(e.title);
        e.path = base + ".txt";
        for (int n = 2; std::ifstream(e.path); n++) e.path = base + "-" + std::to_string(n) + ".txt";
    }
    std::ofstream f(e.path, std::ios::binary);
    if (!f) { e.msg = "Cannot write " + e.path; e.msgErr = true; return false; }
    std::string id = FileName(e.path);
    id = id.substr(0, id.size() - 4);
    f << "# AwaySoMuch custom/" << id << " (made in the level editor)\n";
    f << "title: " << e.title << "\n";
    f << "text: " << e.text << "\n";
    std::string goal;
    const std::pair<int, const char*> goals[] = { { GOAL_AT_EXIT, "exit" }, { GOAL_ALL_BITS, "bits" },
        { GOAL_ALL_PACKETS, "packets" }, { GOAL_ALL_OUTPUT, "output" }, { GOAL_MEM, "mem" } };
    for (auto& g : goals) if (e.goal & g.first) goal += std::string(goal.empty() ? "" : " ") + g.second;
    f << "goal: " << (goal.empty() ? "exit" : goal) << "\n";
    f << "dir: " << kDirNames[e.dir & 3] << "\n";
    f << "stars: " << (e.starBlocks.empty() ? "0" : e.starBlocks) << " " << (e.starClocks.empty() ? "0" : e.starClocks) << "\n";
    if (!TrimS(e.input).empty()) f << "input: " << TrimS(e.input) << "\n";
    if (!TrimS(e.output).empty()) f << "output: " << TrimS(e.output) << "\n";
    for (auto& l : e.keep) f << l << "\n";
    f << "map:\n";
    for (auto& r : e.rows) f << r << "\n";
    if (!e.tail.empty()) {
        f << "\n";
        for (auto& l : e.tail) f << l << "\n";
    }
    e.dirty = false;
    return true;
}

// 存檔後重讀所有關卡（自訂關卡排在最後面，故事關卡的編號不會變）。回傳這一關的 index，讀不進來 = -1
int ReloadAndFind(App& a) {
    LevelSet ns;
    std::string err;
    if (!LoadAllLevels("levels", ns, err)) { a.edit.msg = err; a.edit.msgErr = true; return -1; }
    ns.map = a.set.map;
    a.set = std::move(ns);
    std::string file = FileName(a.edit.path);
    for (auto& ce : a.set.customErrors)
        if (ce.find(file) != std::string::npos) { a.edit.msg = ce; a.edit.msgErr = true; return -1; }
    std::string id = "custom/" + file.substr(0, file.size() - 4);
    int idx = a.set.Find(id);
    if (idx < 0) { a.edit.msg = "Saved, but " + id + " did not load"; a.edit.msgErr = true; return -1; }
    a.edit.msg = "Saved " + a.edit.path;
    a.edit.msgErr = false;
    return idx;
}

void Resize(LevelEditor& e, int dw, int dh) {
    int w = (int)e.rows[0].size() + dw, h = (int)e.rows.size() + dh;
    if (w < MIN_W || w > MAP_MAX_W || h < MIN_H || h > MAP_MAX_H) return;
    for (auto& r : e.rows) r.resize(w, '#');
    e.rows.resize(h, std::string(w, '#'));
    e.dirty = true;
}

// 單行文字欄：點一下開始打字，Enter / Tab / 點別的地方結束
void Field(LevelEditor& e, int id, Rectangle r, const char* label, std::string& s, size_t maxLen, bool numeric = false) {
    DrawText(label, (int)r.x, (int)r.y - 18, 16, ui::DIM);
    bool on = e.focus == id;
    DrawRectangleRec(r, on ? ui::PANEL_HI : ui::BG);
    DrawRectangleLinesEx(r, 2, on ? ui::ACCENT : ui::BORDER);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (ui::Hover(r)) e.focus = id;
        else if (on) e.focus = -1;
    }
    if (e.focus == id) {
        for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
            if (ch < 32 || ch > 126 || s.size() >= maxLen) continue;
            if (numeric && !std::isdigit(ch)) continue;
            s += (char)ch;
            e.dirty = true;
        }
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !s.empty()) { s.pop_back(); e.dirty = true; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_TAB)) e.focus = -1;
    }
    // 太長就只顯示後面（打字的地方）
    std::string shown = s;
    while (!shown.empty() && MeasureText(shown.c_str(), 16) > r.width - 16) shown.erase(0, 1);
    if (on && ((int)(GetTime() * 2) % 2 == 0)) shown += "_";
    DrawText(shown.c_str(), (int)r.x + 8, (int)(r.y + (r.height - 16) / 2), 16, ui::TEXT);
}

}  // namespace

int SaveLevelEditor(App& a) {
    a.edit.focus = -1;
    return SaveEditor(a.edit) ? ReloadAndFind(a) : -1;
}

void OpenLevelEditor(App& a, int index) {
    if (index >= 0 && index < (int)a.set.levels.size() && a.set.levels[index].custom) {
        std::string path = "levels/" + a.set.levels[index].id + ".txt";
        if (!LoadIntoEditor(a.edit, path)) { NewLevel(a.edit); a.edit.msg = "Cannot read " + path; a.edit.msgErr = true; }
        else a.edit.msg = "Editing " + path;
    } else NewLevel(a.edit);
    a.showCustom = false;
    a.screen = Screen::Editor;
}

void DrawLevelEditor(App& a) {
    LevelEditor& e = a.edit;
    if (e.rows.empty()) NewLevel(e);
    const int W = (int)e.rows[0].size(), H = (int)e.rows.size();

    DrawText("LEVEL EDITOR", 20, 22, 30, ui::ACCENT);
    std::string file = e.path.empty() ? "(new level, not saved yet)" : e.path + (e.dirty ? "  *" : "");
    DrawText(file.c_str(), 290, 30, 16, e.dirty ? ui::C_YELLOW : ui::DIM);

    // ---- 地圖 ----
    float s = std::min(std::min(kGrid.width / W, kGrid.height / H), 48.0f);
    float ox = kGrid.x + (kGrid.width - s * W) / 2, oy = kGrid.y + (kGrid.height - s * H) / 2;
    DrawRectangleRec(kGrid, ui::BG);
    DrawRectangleLinesEx(kGrid, 2, ui::BORDER);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) DrawEditorCell(e.rows[y][x], e.dir, x, y, ox + x * s, oy + y * s, s);
    Vector2 m = GetMousePosition();
    int gx = (int)std::floor((m.x - ox) / s), gy = (int)std::floor((m.y - oy) / s);
    if (e.focus < 0 && gx >= 0 && gy >= 0 && gx < W && gy < H) {
        DrawRectangleLinesEx({ ox + gx * s, oy + gy * s, s, s }, 2, ui::ACCENT);
        char paint = IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? e.brush : IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ? '.' : 0;
        if (paint && e.rows[gy][gx] != paint) {
            if (paint == '@') for (auto& r : e.rows) for (auto& c : r) if (c == '@') c = '.';
            e.rows[gy][gx] = paint;
            e.dirty = true;
        }
        char info[64];
        std::snprintf(info, sizeof info, "(%d,%d)", gx, gy);
        DrawText(info, (int)(kGrid.x + kGrid.width) - MeasureText(info, 16) - 8, (int)kGrid.y - 20, 16, ui::DIM);
    }
    DrawText(e.msg.c_str(), 20, (int)(kGrid.y + kGrid.height) + 14, 16, e.msgErr ? ui::C_RED : ui::C_GREEN);
    DrawText("Left: paint   Right: erase   R: turn robot   Ctrl+S: save   F5: test   Esc: back", 20, 770, 16, ui::DIM);

    // ---- 筆刷 ----
    const float px = 880, pw = 380;
    DrawText("BRUSH", (int)px, 70, 16, ui::DIM);
    for (int i = 0; i < (int)(sizeof kBrushes / sizeof kBrushes[0]); i++) {
        Rectangle r = { px + (i % 3) * (pw / 3), 90.0f + (i / 3) * 30, pw / 3 - 6, 26 };
        bool sel = e.brush == kBrushes[i].c, hover = ui::Hover(r);
        DrawRectangleRec(r, sel ? ui::PANEL_HI : ui::BG);
        DrawRectangleLinesEx(r, sel ? 2.0f : 1.0f, sel ? ui::ACCENT : hover ? ui::TEXT : ui::BORDER);
        DrawEditorCell(kBrushes[i].c, 1, i, 0, r.x + 2, r.y + 2, 22);
        DrawText(kBrushes[i].name, (int)r.x + 30, (int)r.y + 5, 16, sel ? ui::TEXT : ui::DIM);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) e.brush = kBrushes[i].c;
    }

    // ---- 欄位 ----
    float y = 352;
    Field(e, 0, { px, y, pw, 28 }, "Title", e.title, 40);
    y += 52;
    Field(e, 1, { px, y, pw, 28 }, "Text (top bar, 90 chars max)", e.text, 90);
    y += 46;
    DrawText("Goal", (int)px, (int)y, 16, ui::DIM);
    const std::pair<int, const char*> goals[] = { { GOAL_AT_EXIT, "exit" }, { GOAL_ALL_BITS, "bits" },
        { GOAL_ALL_PACKETS, "packets" }, { GOAL_ALL_OUTPUT, "output" } };
    for (int i = 0; i < 4; i++) {
        bool on = (e.goal & goals[i].first) != 0;
        if (ui::Button({ px + 44 + i * 84.0f, y - 4, 82, 26 }, goals[i].second, true, on)) { e.goal ^= goals[i].first; e.dirty = true; }
    }
    y += 50;
    Field(e, 2, { px, y, pw, 28 }, "Input (numbers on I)", e.input, 200);
    y += 52;
    Field(e, 3, { px, y, pw, 28 }, "Output (answers at U)", e.output, 200);
    y += 52;
    Field(e, 4, { px, y, 80, 28 }, "Star blocks", e.starBlocks, 4, true);
    Field(e, 5, { px + 110, y, 80, 28 }, "Star clocks", e.starClocks, 5, true);
    DrawText("Robot", (int)px + 220, (int)y - 18, 16, ui::DIM);
    if (ui::Button({ px + 220, y, 160, 28 }, kDirNames[e.dir & 3])) { e.dir = (e.dir + 1) & 3; e.dirty = true; }
    y += 44;
    char size[32];
    std::snprintf(size, sizeof size, "Size %d x %d", W, H);
    DrawText(size, (int)px, (int)y + 6, 16, ui::TEXT);
    if (ui::Button({ px + 130, y, 56, 26 }, "W-")) Resize(e, -1, 0);
    if (ui::Button({ px + 192, y, 56, 26 }, "W+")) Resize(e, 1, 0);
    if (ui::Button({ px + 262, y, 56, 26 }, "H-")) Resize(e, 0, -1);
    if (ui::Button({ px + 324, y, 56, 26 }, "H+")) Resize(e, 0, 1);

    // ---- 按鈕 ----
    bool typing = e.focus >= 0;
    bool save = ui::Button({ px, 700, 120, 40 }, "Save") || (!typing && IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_S));
    bool test = ui::Button({ px + 130, 700, 120, 40 }, "Test") || (!typing && IsKeyPressed(KEY_F5));
    bool back = ui::Button({ px + 260, 700, 120, 40 }, "Back") || (!typing && IsKeyPressed(KEY_ESCAPE));
    if (!typing && IsKeyPressed(KEY_R)) { e.dir = (e.dir + 1) & 3; e.dirty = true; }
    if (typing && IsKeyPressed(KEY_ESCAPE)) e.focus = -1;

    if (save || test) {
        int idx = SaveLevelEditor(a);
        if (test && idx >= 0) {
            e.testing = true;
            EnterLevel(a, idx);
            return;
        }
    }
    if (back) {
        if (e.dirty && e.msg != "Unsaved changes: press Back again to drop them") {
            e.msg = "Unsaved changes: press Back again to drop them";
            e.msgErr = true;
        } else {
            e.dirty = false;
            a.screen = Screen::LevelSelect;
            a.showCustom = true;
        }
    }
}
