// =============================================================================
//  briefing.cpp — 關卡簡報：進關卡時自動打開
//
//  上面是完整的任務說明（頂端那條放不下的部分也看得到），
//  下面是這關 new: 開放的指令：左邊清單、右邊是用法、說明和範例程式。
//  內容來自 levels/reference.txt；範例只用這關開放的指令，CoreTest --check 會檢查。
//  隨時可以按控制列的 Intro 再打開。
// =============================================================================
#include "game.h"
#include "ui.h"
#include <cstdio>

using namespace ui;

static bool s_justOpened = false;           // 打開的那一幀不要處理按鍵（Next Level 的 Enter 不要直接把它關掉）

void OpenBriefing(App& a) {
    a.showBrief = true;
    a.briefSel = 0;
    a.running = false;
    s_justOpened = true;
}

// 右邊：一個指令的用法、說明、範例。超出 bottom 的部分不畫
void DrawRefEntry(const RefEntry& e, int x, int y, int w, int bottom) {
    const int LINE_H = 26, CODE_H = 24;
    BeginScissorMode(x, y, w, bottom - y);
    DrawText(e.syntax.c_str(), x, y, 30, ACCENT);
    y += 40;
    DrawText(e.brief.c_str(), x, y, FONT, C_YELLOW);
    y += LINE_H + 8;
    for (const auto& para : e.text) {
        for (const auto& line : WrapText(para, w, FONT)) {
            DrawText(line.c_str(), x, y, FONT, TEXT);
            y += LINE_H;
        }
        y += 6;
    }
    if (!e.example.empty()) {
        y += 6;
        DrawText("Example", x, y, FONT, DIM);
        y += LINE_H + 2;
        int h = (int)e.example.size() * CODE_H + 16;
        DrawRectangle(x, y, w, h, BG);
        DrawRectangleLines(x, y, w, h, BORDER);
        for (size_t i = 0; i < e.example.size(); i++)
            DrawAsmLine(e.example[i], (float)x + 14, (float)y + 8 + (float)i * CODE_H);
    }
    EndScissorMode();
}

static bool HasTile(const LevelDef& d, int tile) {
    if (tile == T_VIRUS && d.nenemies > 0) return true;
    for (int y = 0; y < d.mapH; y++)
        for (int x = 0; x < d.mapW; x++)
            if ((d.lmap[y * MAP_STRIDE + x] & 15) == tile) return true;
    return false;
}

static std::vector<std::string> BriefingItems(const App& a, const LevelInfo& lv) {
    std::vector<std::string> items = lv.newItems;
    static const int SPECIAL_TILES[] = { T_ICE, T_BELT, T_DOOR, T_SWITCH, T_LOCK, T_PORTAL, T_VIRUS, T_PACKET, T_SLOT };
    const auto& serLevels = a.set.series[lv.series].levels;
    for (int t : SPECIAL_TILES) {
        if (!HasTile(lv.def, t)) continue;
        bool seenBefore = false;
        for (int idx : serLevels) {
            if (&a.set.levels[idx] == &lv) break;
            if (HasTile(a.set.levels[idx].def, t)) { seenBefore = true; break; }
        }
        if (!seenBefore) items.push_back(TileName(t));
    }
    return items;
}

void DrawBriefing(App& a) {
    const LevelInfo& lv = a.set.levels[a.cur];
    std::vector<std::string> items = BriefingItems(a, lv);
    int count = (int)items.size();
    if (a.briefSel >= count) a.briefSel = count > 0 ? count - 1 : 0;

    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.6f));
    float boxH = count > 0 ? SCREEN_H - 80.0f : 360.0f;       // 沒有新指令：小視窗就好
    Rectangle box = { 90, (SCREEN_H - boxH) / 2, SCREEN_W - 180.0f, boxH };
    Panel(box, nullptr);
    DrawRectangleLinesEx(box, 3, ACCENT);
    int x = (int)box.x + 28, right = (int)(box.x + box.width) - 28;

    // ---- 標題和任務說明 ----
    char title[128];
    std::snprintf(title, sizeof title, "%s  -  %s", lv.code.c_str(), ui::Tr(lv.title.c_str()));
    int y = (int)box.y + 22;
    DrawText(title, x, y, 30, ACCENT);
    y += 46;
    if (!lv.log.empty()) {                                      // log:：系統日誌（劇情），淡色放在任務說明上面
        for (const auto& line : WrapText("> " + lv.log, right - x, FONT)) {
            DrawText(line.c_str(), x, y, FONT, DIM);
            y += 26;
        }
        y += 6;
    }
    for (const auto& line : WrapText(lv.text, right - x, FONT)) {
        DrawText(line.c_str(), x, y, FONT, TEXT);
        y += 26;
    }
    if (!lv.banned.empty()) {                                   // ban:：這關故障不能用的東西
        std::string broken = "BROKEN IN THIS LEVEL:";
        for (const auto& b : lv.banned) broken += "  " + b;
        y += 6;
        DrawText(broken.c_str(), x, y, FONT, C_RED);
        y += 26;
    }
    if (!lv.badges.empty()) {                                   // badge:：三顆星以外的挑戰
        auto it = a.progress.badges.find(lv.id);
        int got = it == a.progress.badges.end() ? 0 : it->second;
        std::string s = "BADGES:";
        for (size_t k = 0; k < lv.badges.size(); k++)
            s += "  " + lv.badges[k].name + " (" + BadgeRule(lv.badges[k]) + ")" + ((got >> k & 1) ? " - got it" : "");
        y += 6;
        for (const auto& line : WrapText(s, right - x, FONT)) { DrawText(line.c_str(), x, y, FONT, C_GREEN); y += 26; }
    }
    y += 10;
    DrawLine(x, y, right, y, BORDER);
    y += 16;

    int footY = (int)(box.y + box.height) - 66;

    // ---- 這關的新指令 ----
    if (count == 0) {
        DrawText("NOTHING NEW TO LEARN HERE", x, y, FONT, C_YELLOW);
        DrawText("Everything you need is already unlocked. Combine what you know.", x, y + 40, FONT, TEXT);
        DrawText("Stuck? Press F1 (Hint) for tips, one at a time.", x, y + 72, FONT, DIM);
    } else {
        char head[64];
        std::snprintf(head, sizeof head, "NEW IN THIS LEVEL  (%d)", count);
        DrawText(head, x, y, FONT, C_YELLOW);
        y += 40;

        // 左邊清單
        const int LIST_W = 190, ITEM_H = 36;
        for (int i = 0; i < count; i++) {
            Rectangle r = { (float)x, (float)(y + i * ITEM_H), (float)LIST_W, (float)ITEM_H - 4 };
            bool sel = i == a.briefSel;
            bool hover = Hover(r);
            if (sel || hover) DrawRectangleRec(r, PANEL_HI);
            if (sel) DrawRectangle((int)r.x, (int)r.y, 4, (int)r.height, ACCENT);
            const RefEntry* e = a.ref.Find(items[i]);
            std::string name = e ? e->name : items[i];
            DrawText(name.c_str(), (int)r.x + 16, (int)r.y + 6, FONT, !e ? C_RED : sel ? TEXT : DIM);
            if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) a.briefSel = i;
        }

        // 右邊說明
        int dx = x + LIST_W + 28, dw = right - dx;
        const RefEntry* e = a.ref.Find(items[a.briefSel]);
        if (e) DrawRefEntry(*e, dx, y, dw, footY - 12);
        else {
            std::string why = a.refError.empty()
                ? "'" + items[a.briefSel] + "' is missing from levels/reference.txt (run CoreTest --check)."
                : a.refError;
            for (const auto& line : WrapText(why, dw, FONT)) { DrawText(line.c_str(), dx, y, FONT, C_RED); y += 26; }
        }
    }

    // ---- 底下：按鍵說明和開始按鈕 ----
    const char* keys = count > 1 ? "Up / Down: next instruction     Intro button: show this again     F1: hints"
                                 : "Intro button: show this again     F1: hints";
    DrawText(keys, x, footY + 14, FONT, DIM);
    bool keysOk = !s_justOpened;
    s_justOpened = false;
    bool close = Button({ (float)right - 200, (float)footY, 200, 44 }, "Start (Enter)");
    if (keysOk) {
        if (count > 0 && (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN))) a.briefSel = (a.briefSel + 1) % count;
        if (count > 0 && (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP))) a.briefSel = (a.briefSel + count - 1) % count;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_ESCAPE)) close = true;
    }
    if (close) a.showBrief = false;
}
