// =============================================================================
//  complete.cpp — 程式區的 Tab 自動補全（docs/編輯器輔助計畫.md 第 1 節）
//
//  打一個字的開頭就跳出候選清單，Tab 補完、↑↓ 選、Esc 關、Enter 照常換行。
//  只列這一關能用的東西（IsAllowedIn），不會推薦打了會被 CheckAllowed 擋下的指令。
//  說明文字來自 levels/reference.txt 的 short:。
//
//  候選看游標在這一行的位置決定：
//    第一個字          → 指令（含 jz 這類別名）、.data / .code
//    call 後面          → 機器人程序、自己寫的 PROC
//    跳躍 / loop 後面   → 程式裡的標籤
//    其他運算元        → 暫存器、.data 變數、byte ptr / offset …
//    .data 段的第二個字 → BYTE / WORD …
// =============================================================================
#include "game.h"
#include "ui.h"
#include "util.h"
#include <algorithm>

using namespace ui;

constexpr int COMP_ROWS = 6, COMP_ROW_H = 24, COMP_W = 470;

static bool IsWordChar(char c) { return IsIdentChar(c); }

// 這一行游標前面是不是在註解或字串裡
static bool InCommentOrString(const std::string& s, int col) {
    char quote = 0;
    for (int i = 0; i < col && i < (int)s.size(); i++) {
        char c = s[i];
        if (quote) { if (c == quote) quote = 0; }
        else if (c == '\'' || c == '"') quote = c;
        else if (c == ';') return true;
    }
    return quote != 0;
}

// 游標這一行以上，最後一個段落指示是不是 .data
static bool InDataSection(const App& a, int line) {
    for (int i = line; i >= 0; i--) {
        std::string t = Lower(Trim(a.src[i]));
        if (t.rfind(".data", 0) == 0) return i != line;     // 正在打 .data 這一行本身不算
        if (t.rfind(".code", 0) == 0) return false;
    }
    return false;
}

// 程式裡定義的標籤（name:）、PROC 名稱、.data 變數
static void ScanNames(const App& a, std::vector<std::string>& labels, std::vector<std::string>& procs,
                      std::vector<std::pair<std::string, std::string>>& vars) {
    bool data = false;
    for (int i = 0; i < (int)a.src.size(); i++) {
        std::string t = Trim(a.src[i]);
        size_t semi = t.find(';');
        if (semi != std::string::npos) t = Trim(t.substr(0, semi));
        std::string lt = Lower(t);
        if (lt.rfind(".data", 0) == 0) { data = true; continue; }
        if (lt.rfind(".code", 0) == 0) { data = false; continue; }
        auto w = SplitWords(t);
        if (w.empty()) continue;
        if (data) {
            if (w.size() >= 2 && IsIdentifier(w[0])) vars.push_back({ w[0], Upper(w[1]) });
            continue;
        }
        size_t colon = t.find(':');
        if (colon != std::string::npos && IsIdentifier(Trim(t.substr(0, colon)))) labels.push_back(Trim(t.substr(0, colon)));
        if (w.size() >= 2 && Lower(w[1]) == "proc" && Lower(w[0]) != "main") procs.push_back(w[0]);
    }
}

static bool StartsWithI(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && Lower(s.substr(0, prefix.size())) == Lower(prefix);
}

// 某個名稱在 reference.txt 的一行說明；別名寫成 same as je
static std::string RefDesc(const App& a, const std::string& name, bool* isNew) {
    auto it = a.ref.entries.find(RefKey(name));
    const RefEntry* e = a.ref.Find(name);
    if (isNew && e) {
        *isNew = false;
        for (const auto& item : a.set.levels[a.cur].newItems) if (a.ref.Find(item) == e) *isNew = true;
    }
    if (it != a.ref.entries.end() && !it->second.alias.empty()) return "same as " + it->second.alias;
    return e ? e->brief : "";
}

// 指令有沒有運算元：看 reference.txt 的 syntax（ret、exit 只有一個字）
static bool TakesOperands(const App& a, const std::string& name) {
    const RefEntry* e = a.ref.Find(name);
    if (e) return SplitWords(e->syntax).size() > 1;
    static const char* none[] = { "ret", "exit", "cbw", "cwd", "pusha", "popa", "pushf", "popf", "iret", "cld", "std",
                                  "movsb", "movsw", "cmpsb", "cmpsw", "scasb", "scasw", "stosb", "stosw", "lodsb", "lodsw" };
    for (auto n : none) if (Lower(name) == n) return false;
    return true;
}

static std::vector<CompItem> Candidates(const App& a, int line, int start, const std::string& prefix) {
    const LevelInfo& lv = a.set.levels[a.cur];
    const std::string& s = a.src[line];
    std::vector<CompItem> out;
    auto add = [&](const std::string& text, const std::string& desc, bool isNew = false, bool space = false) {
        if (!StartsWithI(text, prefix)) return;
        for (auto& c : out) if (Lower(c.text) == Lower(text)) return;
        out.push_back({ text, desc, isNew, space });
    };

    // 游標前面的字（去掉開頭的「標籤:」）
    std::string before = s.substr(0, start);
    size_t colon = before.find(':');
    if (colon != std::string::npos && IsIdentifier(Trim(before.substr(0, colon)))) before = before.substr(colon + 1);
    auto words = SplitWords(before);
    bool data = InDataSection(a, line);
    std::vector<std::string> labels, procs;
    std::vector<std::pair<std::string, std::string>> vars;
    ScanNames(a, labels, procs, vars);

    if (data) {
        if (words.size() == 1) {                                // 變數名稱後面：型別
            add("BYTE", "8-bit variable, 0..255");
            add("SBYTE", "signed 8-bit, -128..127");
            add("WORD", "16-bit variable, 0..65535");
            add("SWORD", "signed 16-bit, -32768..32767");
            add("DUP", "repeat a value: 5 DUP(0)");
        }
        return out;
    }
    if (words.empty()) {                                        // 這行第一個字：指令
        if (prefix[0] == '.') {
            if (lv.allowData) { add(".data", "variables go below this line"); add(".code", "the program goes below this line"); }
            return out;
        }
        for (const auto& m : MnemonicNames()) {
            if (!IsAllowedIn(lv, m)) continue;
            // 只列 reference.txt 有寫的寫法（jz、jc 有；jnae 這種少見的別名不列）
            if (m != "call" && !a.ref.Find(m)) continue;
            bool isNew = false;
            std::string desc = m == "call" ? "run a robot routine or your PROC" : RefDesc(a, m, &isNew);
            add(m, desc, isNew, TakesOperands(a, m));
        }
        return out;
    }
    std::string first = Lower(words[0]);
    if (first == "call" && words.size() == 1) {                 // call 後面：機器人程序、自己的 PROC
        for (int bi = 0; bi < BI_COUNT; bi++) {
            std::string name = BuiltinName(bi);
            if (!IsAllowedIn(lv, name)) continue;
            bool isNew = false;
            std::string desc = RefDesc(a, name, &isNew);
            add(name, desc, isNew);
        }
        if (lv.allowProc) for (auto& p : procs) add(p, "your PROC");
        return out;
    }
    int op = LookupMnemonic(first);
    bool jump = op >= 0 && (first[0] == 'j' || first.rfind("loop", 0) == 0);
    if (jump && words.size() == 1) {                            // 跳躍後面：標籤
        for (auto& l : labels) add(l, "label");
        return out;
    }
    if (op < 0) return out;                                     // 第一個字不是指令（例如 main PROC）
    static const char* regs16[] = { "ax", "bx", "cx", "dx", "si", "di", "bp", "sp" };
    for (auto r : regs16) add(r, "16-bit register");
    static const char* regs8[] = { "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh" };
    for (auto r : regs8) {
        std::string big = std::string(1, (char)std::toupper(r[0])) + "X";
        add(r, std::string(r[1] == 'l' ? "low" : "high") + " byte of " + big);
    }
    if (lv.allowData) {
        for (auto& v : vars) add(v.first, "variable (" + v.second + ")");
        add("byte ptr", "use memory as 8 bits");
        add("word ptr", "use memory as 16 bits");
        add("offset", "address of a variable");
        add("lengthof", "number of elements");
        add("sizeof", "size in bytes");
        add("type", "size of one element");
    }
    return out;
}

// 排序：完全一樣 > 開頭一樣；同分照字母（不分大小寫）
static void Rank(std::vector<CompItem>& v, const std::string& prefix) {
    std::stable_sort(v.begin(), v.end(), [&](const CompItem& x, const CompItem& y) {
        bool ex = Lower(x.text) == Lower(prefix), ey = Lower(y.text) == Lower(prefix);
        if (ex != ey) return ex;
        return Lower(x.text) < Lower(y.text);
    });
}

static void Close(App& a) { a.comp.open = false; a.comp.items.clear(); }

// 重新看游標前面的字，決定要不要打開清單
static void Refresh(App& a) {
    Completion& c = a.comp;
    const std::string& s = a.src[a.curLine];
    int end = a.curCol;
    if (end < (int)s.size() && IsWordChar(s[end])) { Close(a); return; }   // 游標要在字的結尾
    int start = end;
    while (start > 0 && IsWordChar(s[start - 1])) start--;
    if (start > 0 && s[start - 1] == '.') start--;              // .data / .code
    if (end - start < 1 || InCommentOrString(s, start)) { Close(a); return; }
    std::string prefix = s.substr(start, end - start);
    if (prefix == ".") { Close(a); return; }
    auto items = Candidates(a, a.curLine, start, prefix);
    Rank(items, prefix);
    if (items.empty() || (items.size() == 1 && Lower(items[0].text) == Lower(prefix))) { Close(a); return; }
    std::string keep = c.open && c.sel < (int)c.items.size() ? c.items[c.sel].text : "";
    c.open = true;
    c.items = items;
    c.sel = 0;
    for (int i = 0; i < (int)items.size(); i++) if (items[i].text == keep) c.sel = i;
    c.line = a.curLine;
    c.startCol = start;
    c.endCol = end;
}

static void Accept(App& a, int index) {
    Completion& c = a.comp;
    if (index < 0 || index >= (int)c.items.size()) return;
    const CompItem& it = c.items[index];
    std::string text = it.text;
    const std::string& s = a.src[c.line];
    bool restEmpty = Trim(s.substr(c.endCol)).empty();
    if (it.space && restEmpty) text += " ";
    int line = c.line, from = c.startCol, to = c.endCol;
    Close(a);
    EditorReplace(a, line, from, to, text);
}

bool CompletionAcceptSelected(App& a) {
    if (!a.comp.open) return false;
    Accept(a, a.comp.sel);
    return true;
}

bool CompletionKeyboard(App& a) {
    Completion& c = a.comp;
    if (!c.open) return false;
    if (c.line != a.curLine || c.line >= (int)a.src.size()) { Close(a); return false; }
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    int n = (int)c.items.size();
    if (IsKeyPressed(KEY_ESCAPE)) { Close(a); return true; }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { Close(a); return false; }   // Enter 照常換行
    if (IsKeyPressed(KEY_TAB)) {
        if (shift) { Close(a); return false; }                  // Shift+Tab：關清單，照常反縮排
        Accept(a, c.sel);
        return true;
    }
    bool used = false;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) { c.sel = (c.sel + 1) % n; used = true; }
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) { c.sel = (c.sel + n - 1) % n; used = true; }
    if (c.sel < c.scroll) c.scroll = c.sel;
    if (c.sel >= c.scroll + COMP_ROWS) c.scroll = c.sel - COMP_ROWS + 1;
    return used;
}

void CompletionAfterInput(App& a, int serialBefore, int lineBefore, int colBefore) {
    if (a.curLine < 0 || a.curLine >= (int)a.src.size()) { Close(a); return; }
    bool edited = a.editSerial != serialBefore;
    if (edited && EditorLastEditWasTyping(a)) Refresh(a);      // 打字 / Backspace：重新篩選
    else if (edited || a.curLine != lineBefore || a.curCol != colBefore) Close(a);   // 其他修改、移動游標：關掉
}

void DrawCompletion(App& a) {
    Completion& c = a.comp;
    if (!c.open) return;
    Vector2 caret;
    if (!EditorCaret(caret) || c.line != a.curLine) { Close(a); return; }
    int n = (int)c.items.size(), rows = std::min(n, COMP_ROWS);
    float h = rows * COMP_ROW_H + 8.0f;
    float x = std::min(caret.x - 8, SCREEN_W - COMP_W - 8.0f), y = caret.y + 24;
    if (y + h > SCREEN_H - 8) y = caret.y - h - 4;               // 太靠下：畫在游標上方
    c.rect = { x, y, (float)COMP_W, h };
    DrawRectangleRec({ x + 4, y + 4, (float)COMP_W, h }, Fade(BLACK, 0.4f));   // 陰影
    DrawRectangleRec(c.rect, PANEL);
    DrawRectangleLinesEx(c.rect, 2, ACCENT);

    bool clicked = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    int clickedItem = -1;
    for (int r = 0; r < rows; r++) {
        int i = c.scroll + r;
        if (i >= n) break;
        const CompItem& it = c.items[i];
        Rectangle row = { x + 4, y + 4 + r * COMP_ROW_H, COMP_W - 8.0f, (float)COMP_ROW_H };
        bool hover = Hover(row);
        if (i == c.sel) DrawRectangleRec(row, { 40, 90, 120, 255 });
        else if (hover) DrawRectangleRec(row, PANEL_HI);
        if (hover && clicked) clickedItem = i;
        DrawText(it.text.c_str(), (int)row.x + 8, (int)row.y + 2, FONT, i == c.sel ? C_YELLOW : TEXT);
        int dx = (int)row.x + 8 + std::max(110, MeasureText(it.text.c_str(), FONT) + 16);
        int right = (int)(row.x + row.width) - (it.isNew ? 44 : 8);
        std::string desc = it.desc;
        while (!desc.empty() && dx + MeasureText(desc.c_str(), FONT) > right) desc.pop_back();
        DrawText(desc.c_str(), dx, (int)row.y + 2, FONT, DIM);
        if (it.isNew) {
            DrawRectangle(right + 4, (int)row.y + 5, 32, 14, C_YELLOW);
            DrawText("NEW", right + 7, (int)row.y + 7, 10, BG);
        }
    }
    if (n > COMP_ROWS) {                                       // 捲軸
        float bh = h * COMP_ROWS / n, by = y + (h - bh) * c.scroll / (n - COMP_ROWS);
        DrawRectangle((int)(x + COMP_W - 5), (int)by, 3, (int)bh, BORDER);
    }
    if (clickedItem >= 0) Accept(a, clickedItem);
    else if (clicked && !CheckCollisionPointRec(GetMousePosition(), c.rect)) Close(a);   // 點外面：關掉
}
