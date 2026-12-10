// =============================================================================
//  skilltree.cpp — 技能樹：所有指令排成一棵樹，學過的點亮
//
//  樹的排法在 levels/skilltree.txt，每個指令的說明和範例在 levels/reference.txt。
//  兩種打開方式：
//    選關畫面（Skill Tree 按鈕 / F2）：點亮 = 已經學會（教它的那一關破了）；
//                                      外框亮 = 下一步可以學（教它的關卡已經開放）
//    關卡畫面（Skills 按鈕 / F2）：    點亮 = 這一關能用；NEW = 這關新開放
//  解鎖規則不在這裡：「哪關能用什麼」一律照關卡檔的 new:（IsAllowedIn）。
//
//  上方分頁（指令百科，docs/編輯器輔助計畫.md 第 2 節）：
//    Instructions = 這棵樹；Registers / Flags / Syntax / Tiles = reference.txt 裡 kind 是
//    reg / flag / syntax / tile 的條目，左邊清單、右邊說明，所有關卡都看得到。
//    Tab / Shift+Tab 或點分頁切換。程式區游標停在一個字上按 Ctrl+F2 → OpenSkillTreeAt。
// =============================================================================
#include "game.h"
#include "ui.h"
#include <cmath>
#include <algorithm>
#include <cstdio>

using namespace ui;

// ---- 版面 ----
constexpr int AREA_X = 40, AREA_W = SCREEN_W - 80;
constexpr int TREE_Y = 84, TREE_B = 540;            // 樹的區域（太長時上下捲動）
constexpr int NODE_H = 32, ROW_STEP = 42;
constexpr Rectangle PANEL_R = { 40, 552, SCREEN_W - 80.0f, 190 };

enum NodeState { NS_DARK, NS_NEXT, NS_LIT };

struct Node {
    std::string name;
    const RefEntry* e = nullptr;
    Rectangle r{};              // 內容座標（還沒減掉捲動）
    Color col{};
    NodeState state = NS_DARK;
    bool isNew = false;         // 在關卡裡打開：這關 new: 有它
    int teach = -1;             // 第一個教它的關卡 index
    bool learned = false;       // 教它的關卡有一關已經破了
};

// ---- 分頁 ----
struct DocTab { const char* title; const char* kind; };   // kind 空字串 = 技能樹
static const DocTab TABS[] = {
    { "Instructions", "" }, { "Registers", "reg" }, { "Flags", "flag" }, { "Syntax", "syntax" }, { "Tiles", "tile" },
};
constexpr int TAB_COUNT = (int)(sizeof(TABS) / sizeof(TABS[0]));
constexpr int TAB_Y = 50, TAB_H = 28;

static bool s_justOpened = false;
static bool s_selectedByKey = false;    // 用鍵盤換選擇時，捲到看得到的地方

static Color Hex(unsigned c) { return { (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c, 255 }; }
static Color Darken(Color c, float k) { return { (unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255 }; }

static std::string LevelName(const LevelInfo& lv) {
    char buf[96];
    if (lv.number == 0) std::snprintf(buf, sizeof buf, "Tutorial");      // 第 0 關的標題本身就是 Tutorial
    else std::snprintf(buf, sizeof buf, "Level %d  %s", lv.number, lv.title.c_str());
    return buf;
}

// 依目前進度算出每個節點的位置和樣子
static std::vector<Node> BuildNodes(const App& a) {
    std::vector<Node> nodes;
    const SkillTree& t = a.tree;
    const LevelInfo* here = a.skillFromLevel ? &a.levels[a.cur] : nullptr;
    auto make = [&](const std::string& name, unsigned color, Rectangle r) {
        Node n;
        n.name = name;
        n.e = a.ref.Find(name);
        n.r = r;
        n.col = Hex(color);
        bool open = false;
        for (int i = 0; i < (int)a.levels.size(); i++)
            for (const auto& item : a.levels[i].newItems) {
                const RefEntry* e = a.ref.Find(item);
                if (!e || e != n.e) continue;
                if (n.teach < 0) n.teach = i;
                if (i < LEVEL_COUNT && a.progress.rec[i].stars > 0) n.learned = true;
                if (i < LEVEL_COUNT && IsUnlocked(a.progress, i)) open = true;
            }
        if (here) {
            n.state = IsAllowedIn(*here, name) ? NS_LIT : NS_DARK;
            for (const auto& item : here->newItems) if (a.ref.Find(item) == n.e) n.isNew = true;
        } else {
            n.state = n.learned ? NS_LIT : open ? NS_NEXT : NS_DARK;
        }
        nodes.push_back(n);
    };
    // 主幹：一排置中；每格照名字長短給寬度（TurnRight 比 je 寬），間隔平均分
    int tn = (int)t.trunk.names.size();
    std::vector<float> tw(tn);
    float total = 0;
    for (int i = 0; i < tn; i++) { tw[i] = std::fmax(60.0f, (float)MeasureText(t.trunk.names[i].c_str(), FONT) + 20); total += tw[i]; }
    float gap = tn > 1 ? std::fmin(30.0f, std::fmax(4.0f, (AREA_W - total) / (tn - 1))) : 0;
    float tx = AREA_X + (AREA_W - total - gap * (tn - 1)) / 2;
    for (int i = 0; i < tn; i++) {
        make(t.trunk.names[i], t.trunk.color, { tx, 8, tw[i], NODE_H });
        tx += tw[i] + gap;
    }
    // 分支：一欄一欄
    int nb = (int)t.branches.size();
    if (nb > 0) {
        float colW = (float)AREA_W / nb;
        float w = colW - 16 < 116 ? colW - 16 : 116;
        for (int b = 0; b < nb; b++) {
            float cx = AREA_X + colW * (b + 0.5f);
            for (int i = 0; i < (int)t.branches[b].names.size(); i++)
                make(t.branches[b].names[i], t.branches[b].color, { cx - w / 2, 122.0f + i * ROW_STEP, w, NODE_H });
        }
    }
    return nodes;
}

static int FindNode(const std::vector<Node>& nodes, const std::string& name) {
    for (int i = 0; i < (int)nodes.size(); i++) if (nodes[i].name == name) return i;
    return -1;
}

void OpenSkillTree(App& a, bool fromLevel) {
    a.showSkills = true;
    a.skillTab = 0;
    a.skillFromLevel = fromLevel;
    a.skillDetail = false;
    a.skillScroll = 0;
    a.running = false;
    s_justOpened = true;
    s_selectedByKey = true;
    a.skillSel.clear();
    if (!a.treeError.empty()) return;
    auto nodes = BuildNodes(a);
    // 預設選：關卡裡 = 這關第一個新指令；選關畫面 = 第一個「下一步可以學」的
    for (const auto& n : nodes) {
        if ((fromLevel && n.isNew) || (!fromLevel && n.state == NS_NEXT)) { a.skillSel = n.name; break; }
    }
    if (a.skillSel.empty() && !nodes.empty()) a.skillSel = nodes[0].name;
}

// 這個分頁的條目（不含 alias），照 reference.txt 裡的順序
static std::vector<const RefEntry*> TabEntries(const App& a, int tab) {
    std::vector<const RefEntry*> out;
    for (const auto& kv : a.ref.entries)
        if (kv.second.alias.empty() && kv.second.kind == TABS[tab].kind) out.push_back(&kv.second);
    std::sort(out.begin(), out.end(), [](const RefEntry* x, const RefEntry* y) { return x->line < y->line; });
    return out;
}

static bool OnTree(const SkillTree& t, const RefEntry* e) {
    auto has = [&](const SkillBranch& b) {
        for (const auto& n : b.names) if (RefKey(n) == RefKey(e->name)) return true;
        return false;
    };
    if (has(t.trunk)) return true;
    for (const auto& b : t.branches) if (has(b)) return true;
    return false;
}

void OpenSkillTreeAt(App& a, const std::string& word) {
    OpenSkillTree(a, true);
    if (!a.treeError.empty() || word.empty()) return;
    const RefEntry* e = a.ref.Find(word);               // alias 會跟過去：al → AX、jz → je
    if (!e) return;                                     // 不認得的字：照一般方式打開
    if (OnTree(a.tree, e)) {                            // 指令：樹上選它，直接打開完整說明
        for (const auto& n : BuildNodes(a))
            if (RefKey(n.name) == RefKey(e->name)) { a.skillSel = n.name; break; }
        a.skillDetail = true;
        return;
    }
    for (int t = 1; t < TAB_COUNT; t++)                 // 暫存器、旗標、語法、格子：切到那個分頁
        if (e->kind == TABS[t].kind) { a.skillTab = t; a.docSel = e->name; return; }
}

// 方向鍵：往那個方向找最近的節點（偏離越多越不優先）
static int Neighbor(const std::vector<Node>& nodes, int from, int dx, int dy) {
    Vector2 c = { nodes[from].r.x + nodes[from].r.width / 2, nodes[from].r.y + nodes[from].r.height / 2 };
    int best = -1;
    float bestScore = 1e9f;
    for (int i = 0; i < (int)nodes.size(); i++) {
        if (i == from) continue;
        float ox = nodes[i].r.x + nodes[i].r.width / 2 - c.x, oy = nodes[i].r.y + nodes[i].r.height / 2 - c.y;
        float along = ox * dx + oy * dy, side = std::fabs(ox * dy) + std::fabs(oy * dx);
        if (along <= 4) continue;
        float score = along + side * 3;
        if (score < bestScore) { bestScore = score; best = i; }
    }
    return best;
}

static void Wire(Vector2 p, Vector2 q, bool lit, Color col) {
    DrawLineEx(p, q, 3, lit ? Darken(col, 0.85f) : BORDER);
}

static std::string StatusText(const App& a, const Node& n, Color& c) {
    std::string where = n.teach >= 0 ? LevelName(a.levels[n.teach]) : "no level yet";
    if (a.skillFromLevel) {
        if (n.isNew) { c = C_YELLOW; return "NEW in this level"; }
        if (n.state == NS_LIT) { c = C_GREEN; return "Usable in this level"; }
        c = DIM;
        return "Not available in this level  (taught in " + where + ")";
    }
    if (n.state == NS_LIT) { c = C_GREEN; return "Learned  (" + where + ")"; }
    if (n.state == NS_NEXT) { c = C_YELLOW; return "Learn it next in " + where; }
    c = DIM;
    return "Locked  (taught in " + where + ")";
}

// 選中節點的完整說明（跟關卡簡報同一個版面）
static void DrawDetail(App& a, const Node& n) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.65f));
    Rectangle box = { 140, 50, SCREEN_W - 280.0f, SCREEN_H - 100.0f };
    DrawRectangleRec(box, PANEL);
    DrawRectangleLinesEx(box, 2, n.col);
    int x = (int)box.x + 28, y = (int)box.y + 20;
    DrawText(n.name.c_str(), x, y, 40, n.col);
    Color sc;
    std::string st = StatusText(a, n, sc);
    DrawText(st.c_str(), x + MeasureText(n.name.c_str(), 40) + 24, y + 14, FONT, sc);
    float by = box.y + box.height - 60;
    DrawLine(x, y + 54, (int)(box.x + box.width) - 28, y + 54, BORDER);
    if (n.e) DrawRefEntry(*n.e, x, y + 70, (int)box.width - 56, (int)by - 10);
    bool keys = !s_justOpened;
    if (Button({ box.x + box.width / 2 - 110, by, 220, 44 }, "Back (Esc)") ||
        (keys && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))))
        a.skillDetail = false;
}

// ---- 分頁 1–4：左邊清單、右邊說明 ----
static void DrawDocTab(App& a, bool keys) {
    auto list = TabEntries(a, a.skillTab);
    if (list.empty()) {
        TextCentered("Nothing here yet: add entries with this kind: to levels/reference.txt", SCREEN_W / 2, 300, FONT, DIM);
        if (keys && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F2))) a.showSkills = false;
        return;
    }
    int sel = 0;
    for (int i = 0; i < (int)list.size(); i++) if (list[i]->name == a.docSel) sel = i;

    const int top = 92, rowH = 30, bottom = 740;
    Rectangle listR = { (float)AREA_X, (float)top, 300, (float)(bottom - top) };
    Panel(listR, nullptr);
    BeginScissorMode((int)listR.x, top, (int)listR.width, bottom - top);
    for (int i = 0; i < (int)list.size(); i++) {
        Rectangle r = { listR.x + 6, (float)(top + 8 + i * rowH), listR.width - 12, (float)(rowH - 2) };
        bool hv = Hover(r);
        if (i == sel) DrawRectangleRec(r, { 40, 70, 110, 255 });
        else if (hv) DrawRectangleRec(r, PANEL_HI);
        DrawText(list[i]->name.c_str(), (int)r.x + 10, (int)r.y + 4, FONT, i == sel ? WHITE : TEXT);
        if (hv && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) sel = i;
    }
    EndScissorMode();

    Rectangle body = { listR.x + listR.width + 16, (float)top, AREA_W - listR.width - 16, (float)(bottom - top) };
    Panel(body, nullptr);
    const RefEntry& e = *list[sel];
    int bx = (int)body.x + 24, bw = (int)body.width - 48;
    int seeY = (int)(body.y + body.height) - 36;
    DrawRefEntry(e, bx, (int)body.y + 20, bw, e.see.empty() ? seeY + 30 : seeY - 6);
    if (!e.see.empty()) {
        std::string see = "See also:";
        for (const auto& w : e.see) see += "  " + w;
        DrawText(see.c_str(), bx, seeY, FONT, DIM);
    }
    TextCentered("Up / Down / click: select    Tab: next page    Esc: back", SCREEN_W / 2, SCREEN_H - 40, FONT, DIM);

    if (keys) {
        if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) sel = (sel + (int)list.size() - 1) % (int)list.size();
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) sel = (sel + 1) % (int)list.size();
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F2)) a.showSkills = false;
    }
    a.docSel = list[sel]->name;
}

void DrawSkillTree(App& a) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, BG);
    for (int y = 0; y < SCREEN_H; y += 40) DrawLine(0, y, SCREEN_W, y, Darken(PCB, 0.6f));
    for (int x = 0; x < SCREEN_W; x += 40) DrawLine(x, 0, x, SCREEN_H, Darken(PCB, 0.6f));
    bool keys = !s_justOpened;
    s_justOpened = false;

    DrawText("SKILL TREE", AREA_X, 16, 30, ACCENT);
    std::string sub = a.skillFromLevel
        ? LevelName(a.levels[a.cur]) + ":  lit = you can use it in this level"
        : "Clear a level to light up the instructions it teaches";
    DrawText(sub.c_str(), AREA_X + MeasureText("SKILL TREE", 30) + 24, 24, FONT, DIM);

    if (!a.treeError.empty()) {
        TextCentered("The skill tree could not be loaded:", SCREEN_W / 2, 300, FONT, C_RED);
        TextCentered(a.treeError.c_str(), SCREEN_W / 2, 330, FONT, C_RED);
        if (Button({ SCREEN_W / 2 - 100.0f, 400, 200, 44 }, "Back (Esc)") || (keys && IsKeyPressed(KEY_ESCAPE)))
            a.showSkills = false;
        return;
    }

    // ---- 分頁列（點或 Tab / Shift+Tab 切換）----
    if (!a.skillDetail) {
        float tx = AREA_X;
        for (int t = 0; t < TAB_COUNT; t++) {
            float w = (float)MeasureText(TABS[t].title, FONT) + 28;
            Rectangle r = { tx, (float)TAB_Y, w, (float)TAB_H };
            bool on = t == a.skillTab, hv = Hover(r);
            DrawRectangleRec(r, on ? Color{ 30, 70, 100, 255 } : PANEL);
            DrawRectangleLinesEx(r, 2, on ? ACCENT : hv ? DIM : BORDER);
            DrawText(TABS[t].title, (int)r.x + 14, (int)r.y + 4, FONT, on ? WHITE : hv ? TEXT : DIM);
            if (hv && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) a.skillTab = t;
            tx += w + 8;
        }
        if (keys && IsKeyPressed(KEY_TAB)) {
            bool back = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            a.skillTab = (a.skillTab + (back ? TAB_COUNT - 1 : 1)) % TAB_COUNT;
        }
    }
    if (a.skillTab > 0) { DrawDocTab(a, keys); return; }

    std::vector<Node> nodes = BuildNodes(a);
    int sel = FindNode(nodes, a.skillSel);
    if (sel < 0 && !nodes.empty()) { sel = 0; a.skillSel = nodes[0].name; }

    int lit = 0;
    for (auto& n : nodes) lit += n.state == NS_LIT;
    char count[64];
    std::snprintf(count, sizeof count, a.skillFromLevel ? "Usable here %d / %d" : "Learned %d / %d", lit, (int)nodes.size());
    DrawText(count, SCREEN_W - AREA_X - MeasureText(count, FONT), 24, FONT, C_YELLOW);

    // ---- 捲動：內容比區域高才需要 ----
    float contentH = 0;
    for (auto& n : nodes) contentH = std::fmax(contentH, n.r.y + n.r.height + 8);
    float viewH = TREE_B - TREE_Y, maxScroll = std::fmax(0.0f, contentH - viewH);
    if (!a.skillDetail && CheckCollisionPointRec(GetMousePosition(), { 0, (float)TREE_Y, (float)SCREEN_W, viewH }))
        a.skillScroll -= GetMouseWheelMove() * ROW_STEP;
    if (s_selectedByKey && sel >= 0) {
        const Rectangle& r = nodes[sel].r;
        if (r.y - a.skillScroll < 0) a.skillScroll = r.y - 8;
        if (r.y + r.height - a.skillScroll > viewH) a.skillScroll = r.y + r.height + 8 - viewH;
        s_selectedByKey = false;
    }
    a.skillScroll = std::fmax(0.0f, std::fmin(maxScroll, a.skillScroll));
    float oy = TREE_Y - a.skillScroll;
    auto screenRect = [&](const Rectangle& r) { return Rectangle{ r.x, r.y + oy, r.width, r.height }; };
    auto mid = [&](const Rectangle& r) { return Vector2{ r.x + r.width / 2, r.y + r.height / 2 + oy }; };

    BeginScissorMode(0, TREE_Y, SCREEN_W, (int)viewH);
    // ---- 銅線：兩端都點亮的那段才亮 ----
    const SkillTree& t = a.tree;
    int tn = (int)t.trunk.names.size();
    Color trunkCol = Hex(t.trunk.color);
    for (int i = 0; i + 1 < tn; i++)
        Wire(mid(nodes[i].r), mid(nodes[i + 1].r), nodes[i].state == NS_LIT && nodes[i + 1].state == NS_LIT, trunkCol);
    int idx = tn;
    if (!t.branches.empty() && tn > 0) {
        const Node& last = nodes[tn - 1];
        float busY = 70 + oy;
        bool trunkLit = last.state == NS_LIT;
        float firstX = 1e9f, lastX = -1e9f;
        int k = idx;
        for (auto& b : t.branches) {
            float cx = nodes[k].r.x + nodes[k].r.width / 2;
            firstX = std::fmin(firstX, cx);
            lastX = std::fmax(lastX, cx);
            k += (int)b.names.size();
        }
        Vector2 down = mid(last.r);
        lastX = std::fmax(lastX, down.x);
        Wire({ down.x, down.y }, { down.x, busY }, trunkLit, trunkCol);
        Wire({ firstX, busY }, { lastX, busY }, trunkLit, trunkCol);
        for (auto& b : t.branches) {
            Color bc = Hex(b.color);
            Vector2 top = mid(nodes[idx].r);
            bool anyLit = false;
            for (int i = 0; i < (int)b.names.size(); i++) anyLit = anyLit || nodes[idx + i].state == NS_LIT;
            Wire({ top.x, busY }, top, trunkLit && nodes[idx].state == NS_LIT, bc);
            for (int i = 0; i + 1 < (int)b.names.size(); i++)
                Wire(mid(nodes[idx + i].r), mid(nodes[idx + i + 1].r),
                     nodes[idx + i].state == NS_LIT && nodes[idx + i + 1].state == NS_LIT, bc);
            // 分支標題（蓋在銅線上）
            int tw = MeasureText(b.title.c_str(), FONT);
            DrawRectangle((int)top.x - tw / 2 - 6, (int)busY + 10, tw + 12, 24, BG);
            DrawText(b.title.c_str(), (int)top.x - tw / 2, (int)busY + 12, FONT, anyLit ? bc : DIM);
            idx += (int)b.names.size();
        }
    }
    // ---- 節點 ----
    int hover = -1;
    bool mouseInTree = GetMouseY() >= TREE_Y && GetMouseY() < TREE_B;
    for (int i = 0; i < (int)nodes.size(); i++) {
        const Node& n = nodes[i];
        Rectangle r = screenRect(n.r);
        bool hv = !a.skillDetail && mouseInTree && Hover(r);
        if (hv) hover = i;
        Color fill = n.state == NS_LIT ? Darken(n.col, 0.32f) : PANEL;
        Color border = n.state == NS_LIT ? n.col : n.state == NS_NEXT ? Darken(n.col, 0.75f) : BORDER;
        if (hv) border = ACCENT;
        if (i == sel) DrawRectangleLinesEx({ r.x - 4, r.y - 4, r.width + 8, r.height + 8 }, 3, C_YELLOW);
        DrawRectangleRec(r, fill);
        DrawRectangleLinesEx(r, 2, border);
        int size = MeasureText(n.name.c_str(), FONT) <= r.width - 8 ? FONT : 10;
        TextCentered(n.name.c_str(), (int)(r.x + r.width / 2), (int)(r.y + (r.height - size) / 2), size,
                     n.state == NS_DARK ? DIM : TEXT);
        if (n.isNew) {
            DrawRectangle((int)(r.x + r.width - 26), (int)r.y - 6, 30, 14, C_YELLOW);
            DrawText("NEW", (int)(r.x + r.width - 24), (int)r.y - 4, 10, BG);
        } else if (n.state == NS_NEXT) {
            DrawCircle((int)(r.x + r.width - 2), (int)r.y + 2, 5, C_YELLOW);
        }
    }
    EndScissorMode();
    if (maxScroll > 0) {                                        // 捲軸
        float h = viewH * viewH / contentH, y = TREE_Y + (viewH - h) * a.skillScroll / maxScroll;
        DrawRectangle(SCREEN_W - 14, (int)y, 6, (int)h, BORDER);
    }

    // ---- 下面：選中的指令 ----
    Panel(PANEL_R, nullptr);
    if (sel >= 0) {
        const Node& n = nodes[sel];
        int x = (int)PANEL_R.x + 18, y = (int)PANEL_R.y + 12;
        DrawText(n.name.c_str(), x, y, 30, n.col);
        Color sc;
        std::string st = StatusText(a, n, sc);
        DrawText(st.c_str(), x + MeasureText(n.name.c_str(), 30) + 20, y + 6, FONT, sc);
        if (n.e) {
            DrawText(n.e->syntax.c_str(), x, y + 44, FONT, ACCENT);
            int bx = x + std::max(300, MeasureText(n.e->syntax.c_str(), FONT) + 30);
            DrawText(n.e->brief.c_str(), bx, y + 44, FONT, C_YELLOW);
            int ty = y + 76, w = (int)PANEL_R.width - 36;
            BeginScissorMode(x, ty, w, (int)(PANEL_R.y + PANEL_R.height) - ty - 6);
            for (const auto& para : n.e->text)
                for (const auto& line : WrapText(para, w, FONT)) { DrawText(line.c_str(), x, ty, FONT, TEXT); ty += 24; }
            EndScissorMode();
        }
        if (!a.skillDetail && Button({ PANEL_R.x + PANEL_R.width - 316, PANEL_R.y + 10, 300, 40 }, "Details & example (Enter)"))
            a.skillDetail = true;
    }
    TextCentered("Arrows / click: select    Enter: details & example    Tab: other pages    Esc: back",
                 SCREEN_W / 2, SCREEN_H - 40, FONT, DIM);

    if (a.skillDetail && sel >= 0) { DrawDetail(a, nodes[sel]); return; }

    // ---- 輸入 ----
    if (hover >= 0 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        if (hover == sel) a.skillDetail = true;
        else a.skillSel = nodes[hover].name;
    }
    if (!keys || sel < 0) return;
    int to = -1;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT)) to = Neighbor(nodes, sel, -1, 0);
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)) to = Neighbor(nodes, sel, 1, 0);
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) to = Neighbor(nodes, sel, 0, -1);
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) to = Neighbor(nodes, sel, 0, 1);
    if (to >= 0) { a.skillSel = nodes[to].name; s_selectedByKey = true; }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) a.skillDetail = true;
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F2)) a.showSkills = false;
}
