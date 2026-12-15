// =============================================================================
//  editor.cpp — 程式區（HandleInput / BlockEditor）
//
//  目前是「文字編輯器」：玩家直接打 MASM 原始碼，一行一塊積木。
//    - 打字、Enter（自動縮排）、Backspace / Delete、Tab / Shift+Tab、方向鍵、Home / End、PageUp / PageDown
//    - Ctrl+Z / Ctrl+Y 復原 / 重做、Ctrl+S 存檔、Ctrl+C / Ctrl+X 複製 / 剪下整行、Ctrl+V 貼上
//    - 點左邊設中斷點；執行中高亮目前那一行（黃）、出錯那一行（紅）、跳躍目標箭頭
//    - 停止打字 2 秒自動存到 saves/<系列>/<名稱>.asm（main.cpp），離開關卡也會存
//
//  資料流：a.src（每行文字）是正本 → ReparseProgram → a.prog（積木）→ 執行前 BuildProgram + UploadProgram
//
//  TODO（積木編輯器負責人）：之後要做拖曳積木的話，建議保留這個文字模式當「進階模式」，
//    積木模式只要改 a.src 的某一行再呼叫 Edited() 就好：
//    - 左邊加「積木清單」：只列 LevelInfo.allowedOps / allowedBuiltins 開放的指令
//    - 拖曳積木插入、調整順序；拖出程式區就刪除
//    - 點運算元切換（AX → BX → CX → DX）、數字用滾輪或直接輸入
//    - 跳躍積木用下拉選單選標籤
//    - .data 宣告積木（名稱、型別、初始值、DUP）
// =============================================================================
#include "game.h"
#include "ui.h"
#include "util.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <filesystem>

using namespace ui;

enum { EDIT_NONE, EDIT_TYPE, EDIT_BACK, EDIT_OTHER };

static const Color COMMENT_COLOR = { 90, 105, 135, 255 };
static const double AUTOSAVE_DELAY = 2.0;     // 停止打字幾秒後自動存檔

// ============================================================================
//  原始碼 ↔ Program
// ============================================================================
static std::string JoinSource(const App& a) {
    std::string s;
    for (const auto& l : a.src) { s += l; s += '\n'; }
    return s;
}

static void ApplyBreakpoints(App& a) {
    for (auto& b : a.prog.code) {
        int li = b.line - 1;
        b.breakpoint = li >= 0 && li < (int)a.srcBreak.size() && a.srcBreak[li];
    }
}

void ReparseProgram(App& a) {
    LoadProgramText(JoinSource(a), a.prog);
    ApplyBreakpoints(a);
}

static std::string ExpandTabs(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\t') { do out += ' '; while (out.size() % 4); }
        else if (c != '\r') out += c;
    }
    return out;
}

static EditSnap Snapshot(const App& a) { return { a.src, a.srcBreak, a.curLine, a.curCol }; }

void SetProgramText(App& a, const std::string& text, bool undoable) {
    if (undoable && !a.src.empty()) { a.undo.push_back(Snapshot(a)); a.redo.clear(); }
    else { a.undo.clear(); a.redo.clear(); }
    a.src.clear();
    for (const auto& l : SplitLines(text)) a.src.push_back(ExpandTabs(l));
    while (a.src.size() > 1 && Trim(a.src.back()).empty()) a.src.pop_back();
    if (a.src.empty()) a.src.push_back("");
    a.srcBreak.assign(a.src.size(), 0);
    a.lastEdit = EDIT_NONE;
    a.dirty = false;
    // 游標放在第一個空白行（預設程式就是 main PROC 下面那行），沒有就放最前面
    a.curLine = a.curCol = 0;
    for (int i = 0; i < (int)a.src.size(); i++)
        if (Trim(a.src[i]).empty()) { a.curLine = i; a.curCol = (int)a.src[i].size(); break; }
    a.goalCol = a.curCol;
    a.scrollToCursor = true;
    a.editTime = GetTime();
    ReparseProgram(a);
}

void SaveProgram(App& a) {
    if (a.noSave) { a.dirty = false; return; }
    std::error_code ec;
    std::string path = SavePath(a.set.levels[a.cur]);
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    if (WriteTextFile(path, JoinSource(a))) { a.progSource = path; a.dirty = false; }
    else SetMessage(a, "Cannot save " + path, true);
}

void SaveIfDirty(App& a) {
    if (a.dirty && !a.src.empty()) SaveProgram(a);
}

// ============================================================================
//  編輯動作
// ============================================================================
static bool IsCont(char c) { return ((unsigned char)c & 0xC0) == 0x80; }   // UTF-8 後續位元組

static int PrevBoundary(const std::string& s, int col) {
    if (col <= 0) return 0;
    col--;
    while (col > 0 && IsCont(s[col])) col--;
    return col;
}

static int NextBoundary(const std::string& s, int col) {
    int n = (int)s.size();
    if (col >= n) return n;
    col++;
    while (col < n && IsCont(s[col])) col++;
    return col;
}

static int LeadingSpaces(const std::string& s) {
    int n = 0;
    while (n < (int)s.size() && s[n] == ' ') n++;
    return n;
}

static void ClampCursor(App& a) {
    if (a.src.empty()) { a.src.push_back(""); a.srcBreak.assign(1, 0); }
    if (a.srcBreak.size() != a.src.size()) a.srcBreak.resize(a.src.size(), 0);
    if (a.curLine < 0) a.curLine = 0;
    if (a.curLine >= (int)a.src.size()) a.curLine = (int)a.src.size() - 1;
    const std::string& s = a.src[a.curLine];
    if (a.curCol < 0) a.curCol = 0;
    if (a.curCol > (int)s.size()) a.curCol = (int)s.size();
    while (a.curCol > 0 && a.curCol < (int)s.size() && IsCont(s[a.curCol])) a.curCol--;
}

static void PushUndo(App& a, int kind) {
    bool merge = (kind == EDIT_TYPE || kind == EDIT_BACK) && a.lastEdit == kind && a.lastEditLine == a.curLine;
    if (!merge) {
        a.undo.push_back(Snapshot(a));
        if (a.undo.size() > 300) a.undo.erase(a.undo.begin());
    }
    a.redo.clear();
    a.lastEdit = kind;
    a.lastEditLine = a.curLine;
}

// 每次修改之後：重新切積木、停止執行、標記要存檔
static void Edited(App& a) {
    ClampCursor(a);
    a.editSerial++;
    a.dirty = true;
    a.scrollToCursor = true;
    a.editTime = GetTime();
    a.goalCol = a.curCol;
    ReparseProgram(a);
    ProgramChanged(a);
}

static void Moved(App& a, bool keepGoal = false) {
    ClampCursor(a);
    if (!keepGoal) a.goalCol = a.curCol;
    a.lastEdit = EDIT_NONE;
    a.scrollToCursor = true;
    a.editTime = GetTime();
}

static void InsertText(App& a, const std::string& text) {
    if (text.empty()) return;
    std::string& s = a.src[a.curLine];
    s.insert(a.curCol, text);
    a.curCol += (int)text.size();
}

static void InsertLines(App& a, const std::string& raw) {   // 貼上：可能有好幾行
    std::vector<std::string> parts;
    std::string cur;
    for (char c : raw) {
        if (c == '\n') { parts.push_back(ExpandTabs(cur)); cur.clear(); }
        else cur += c;
    }
    parts.push_back(ExpandTabs(cur));
    std::string tail = a.src[a.curLine].substr(a.curCol);
    a.src[a.curLine] = a.src[a.curLine].substr(0, a.curCol) + parts[0];
    for (size_t i = 1; i < parts.size(); i++) {
        a.curLine++;
        a.src.insert(a.src.begin() + a.curLine, parts[i]);
        a.srcBreak.insert(a.srcBreak.begin() + a.curLine, 0);
    }
    a.curCol = (int)a.src[a.curLine].size();
    a.src[a.curLine] += tail;
}

static void NewLine(App& a) {
    std::string& s = a.src[a.curLine];
    if (a.curCol == 0 && !s.empty()) {                // 在行首按 Enter：上面插一個空行
        a.src.insert(a.src.begin() + a.curLine, "");
        a.srcBreak.insert(a.srcBreak.begin() + a.curLine, 0);
        a.curLine++;
        return;
    }
    std::string left = s.substr(0, a.curCol);
    std::string right = s.substr(a.curCol);
    int indent = std::min(LeadingSpaces(left), (int)left.size());
    // 標籤或 PROC 的下一行自動縮排
    std::string code = Lower(Trim(left.substr(0, left.find(';'))));
    auto words = SplitWords(code);
    bool opensBlock = (!code.empty() && code.back() == ':') || (words.size() >= 2 && words[1] == "proc");
    if (opensBlock && indent < 4) indent = 4;
    right = right.substr(LeadingSpaces(right));
    a.src[a.curLine] = left;
    a.src.insert(a.src.begin() + a.curLine + 1, std::string(indent, ' ') + right);
    a.srcBreak.insert(a.srcBreak.begin() + a.curLine + 1, 0);
    a.curLine++;
    a.curCol = indent;
}

static void Backspace(App& a) {
    std::string& s = a.src[a.curLine];
    if (a.curCol > 0) {
        int from = PrevBoundary(s, a.curCol);
        if (LeadingSpaces(s) >= a.curCol)              // 前面全是空白：退到上一個 4 的倍數
            from = ((a.curCol - 1) / 4) * 4;
        s.erase(from, a.curCol - from);
        a.curCol = from;
    } else if (a.curLine > 0) {                        // 行首：跟上一行合併
        int prevLen = (int)a.src[a.curLine - 1].size();
        a.src[a.curLine - 1] += s;
        a.srcBreak[a.curLine - 1] |= a.srcBreak[a.curLine];
        a.src.erase(a.src.begin() + a.curLine);
        a.srcBreak.erase(a.srcBreak.begin() + a.curLine);
        a.curLine--;
        a.curCol = prevLen;
    }
}

static void DeleteForward(App& a) {
    std::string& s = a.src[a.curLine];
    if (a.curCol < (int)s.size()) {
        s.erase(a.curCol, NextBoundary(s, a.curCol) - a.curCol);
    } else if (a.curLine + 1 < (int)a.src.size()) {    // 行尾：把下一行接上來
        s += a.src[a.curLine + 1];
        a.src.erase(a.src.begin() + a.curLine + 1);
        a.srcBreak.erase(a.srcBreak.begin() + a.curLine + 1);
    }
}

static void Indent(App& a, bool outdent) {
    std::string& s = a.src[a.curLine];
    if (!outdent) {
        int n = 4 - a.curCol % 4;
        s.insert(a.curCol, std::string(n, ' '));
        a.curCol += n;
    } else {
        int n = std::min(4, LeadingSpaces(s));
        s.erase(0, n);
        a.curCol = std::max(0, a.curCol - n);
    }
}

static void DeleteLine(App& a) {
    if (a.src.size() == 1) { a.src[0].clear(); a.srcBreak[0] = 0; a.curCol = 0; return; }
    a.src.erase(a.src.begin() + a.curLine);
    a.srcBreak.erase(a.srcBreak.begin() + a.curLine);
    if (a.curLine >= (int)a.src.size()) a.curLine = (int)a.src.size() - 1;
    a.curCol = std::min(a.goalCol, (int)a.src[a.curLine].size());
}

static void Restore(App& a, std::vector<EditSnap>& from, std::vector<EditSnap>& to) {
    if (from.empty()) return;
    to.push_back(Snapshot(a));
    EditSnap s = from.back();
    from.pop_back();
    a.src = s.src;
    a.srcBreak = s.brk;
    a.curLine = s.line;
    a.curCol = s.col;
    a.lastEdit = EDIT_NONE;
    Edited(a);
}

static bool Pressed(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

static std::string CodepointUtf8(int cp) {
    int size = 0;
    const char* p = CodepointToUTF8(cp, &size);
    return std::string(p, size);
}

bool EditorLastEditWasTyping(const App& a) { return a.lastEdit == EDIT_TYPE || a.lastEdit == EDIT_BACK; }

void EditorReplace(App& a, int line, int fromCol, int toCol, const std::string& text) {
    PushUndo(a, EDIT_OTHER);
    std::string& s = a.src[line];
    s.replace(fromCol, toCol - fromCol, text);
    a.curLine = line;
    a.curCol = fromCol + (int)text.size();
    Edited(a);
    a.lastEdit = EDIT_OTHER;
}

void EditorKeyboard(App& a) {
    ClampCursor(a);
    int serial0 = a.editSerial, line0 = a.curLine, col0 = a.curCol;
    bool compUsed = CompletionKeyboard(a);   // 補全清單開著：Tab / ↑↓ 給清單
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

    // ---- 一般字元 ----
    std::string typed;
    for (int cp = GetCharPressed(); cp != 0; cp = GetCharPressed())
        if (!ctrl && cp >= 32 && cp != 127) typed += CodepointUtf8(cp);
    if (!typed.empty()) { PushUndo(a, EDIT_TYPE); InsertText(a, typed); Edited(a); }

    // ---- Ctrl 快捷鍵 ----
    if (ctrl) {
        if (Pressed(KEY_Z) && !shift) Restore(a, a.undo, a.redo);
        else if (Pressed(KEY_Y) || (Pressed(KEY_Z) && shift)) Restore(a, a.redo, a.undo);
        if (IsKeyPressed(KEY_S)) { SaveProgram(a); if (!a.dirty) SetMessage(a, "Saved " + a.progSource); }
        if (IsKeyPressed(KEY_C)) SetClipboardText((a.src[a.curLine] + "\n").c_str());
        if (IsKeyPressed(KEY_X)) {
            SetClipboardText((a.src[a.curLine] + "\n").c_str());
            PushUndo(a, EDIT_OTHER); DeleteLine(a); Edited(a);
        }
        if (Pressed(KEY_V)) {
            const char* clip = GetClipboardText();
            if (clip && *clip) { PushUndo(a, EDIT_OTHER); InsertLines(a, clip); Edited(a); }
        }
        if (IsKeyPressed(KEY_HOME)) { a.curLine = 0; a.curCol = 0; Moved(a); }
        if (IsKeyPressed(KEY_END)) { a.curLine = (int)a.src.size() - 1; a.curCol = (int)a.src.back().size(); Moved(a); }
        return;
    }

    // ---- 編輯鍵 ----
    if (Pressed(KEY_ENTER) || Pressed(KEY_KP_ENTER)) { PushUndo(a, EDIT_OTHER); NewLine(a); Edited(a); }
    if (Pressed(KEY_BACKSPACE)) { PushUndo(a, EDIT_BACK); Backspace(a); Edited(a); }
    if (Pressed(KEY_DELETE)) { PushUndo(a, EDIT_OTHER); DeleteForward(a); Edited(a); }
    if (Pressed(KEY_TAB) && !compUsed) { PushUndo(a, EDIT_OTHER); Indent(a, shift); Edited(a); }

    // ---- 移動游標 ----
    const std::string& s = a.src[a.curLine];
    if (Pressed(KEY_LEFT)) {
        if (a.curCol > 0) a.curCol = PrevBoundary(s, a.curCol);
        else if (a.curLine > 0) { a.curLine--; a.curCol = (int)a.src[a.curLine].size(); }
        Moved(a);
    }
    if (Pressed(KEY_RIGHT)) {
        if (a.curCol < (int)s.size()) a.curCol = NextBoundary(s, a.curCol);
        else if (a.curLine + 1 < (int)a.src.size()) { a.curLine++; a.curCol = 0; }
        Moved(a);
    }
    int vert = 0;
    if (Pressed(KEY_UP) && !compUsed) vert = -1;
    if (Pressed(KEY_DOWN) && !compUsed) vert = 1;
    if (Pressed(KEY_PAGE_UP)) vert = -15;
    if (Pressed(KEY_PAGE_DOWN)) vert = 15;
    if (vert) { a.curLine += vert; ClampCursor(a); a.curCol = a.goalCol; Moved(a, true); }
    if (IsKeyPressed(KEY_HOME)) {                      // 先跳到第一個非空白字，再按一次到行首
        int first = LeadingSpaces(a.src[a.curLine]);
        a.curCol = a.curCol == first ? 0 : first;
        Moved(a);
    }
    if (IsKeyPressed(KEY_END)) { a.curCol = (int)a.src[a.curLine].size(); Moved(a); }
    CompletionAfterInput(a, serial0, line0, col0);
}

void EditorTypeScript(App& a, const std::string& keys) {
    ClampCursor(a);
    for (size_t i = 0; i < keys.size(); i++) {
        int serial0 = a.editSerial, line0 = a.curLine, col0 = a.curCol;
        char c = keys[i];
        if (c == '\n') { PushUndo(a, EDIT_OTHER); NewLine(a); }
        else if (c == '\b') { PushUndo(a, EDIT_BACK); Backspace(a); }
        else if (c == '\t') {
            if (CompletionAcceptSelected(a)) continue;          // 清單開著：跟按 Tab 一樣補完
            PushUndo(a, EDIT_OTHER); Indent(a, false);
        }
        else { PushUndo(a, EDIT_TYPE); InsertText(a, std::string(1, c)); }
        Edited(a);
        CompletionAfterInput(a, serial0, line0, col0);
    }
}

// ============================================================================
//  畫面
// ============================================================================
// 文字寬度：跟 DrawText 逐字擺放的位置一致（raylib 每個字後面多 fontSize/10 的間距）
static float TextW(const std::string& s) {
    return s.empty() ? 0.0f : (float)MeasureText(s.c_str(), FONT) + FONT / 10;
}

static int ColFromX(const std::string& s, float x) {
    int best = 0;
    float bestD = std::fabs(x);
    for (int c = NextBoundary(s, 0); ; c = NextBoundary(s, c)) {
        float d = std::fabs(TextW(s.substr(0, c)) - x);
        if (d < bestD) { bestD = d; best = c; }
        if (c >= (int)s.size()) break;
    }
    return best;
}

// 這一塊積木會不會算時脈（標籤、PROC、ENDP、常數不算）
static bool IsRealBlock(const Block& b) {
    std::string t = Lower(Trim(b.text));
    if (t.empty() || t.back() == ':') return false;
    auto w = SplitWords(t);
    if (w.size() >= 2 && (w[1] == "proc" || w[1] == "endp" || w[1] == "equ" || w[1] == "=")) return false;
    return true;
}

static bool IsJump(const Insn& in) {
    return (in.op >= OP_JMP && in.op <= OP_LOOPNE) || (in.op == OP_CALL && in.dst.kind == OPK_LABEL);
}

static bool IsTypeWord(const std::string& w) {
    return w == "byte" || w == "sbyte" || w == "word" || w == "sword" || w == "dword" || w == "sdword" ||
           w == "db" || w == "dw" || w == "dd" || w == "equ";
}

// 語法上色：回傳 [from, to) 的顏色區段（沒涵蓋到的部分用 TEXT）
struct Span { int from, to; Color c; };

static std::vector<Span> Highlight(const std::string& s) {
    std::vector<Span> out;
    int n = (int)s.size();
    int codeEnd = n;
    char quote = 0;
    for (int k = 0; k < n; k++) {                      // 找註解的分號（引號裡的不算）
        char c = s[k];
        if (quote) { if (c == quote) quote = 0; }
        else if (c == '\'' || c == '"') quote = c;
        else if (c == ';') { codeEnd = k; break; }
    }
    int i = 0;
    auto skipSpace = [&] { while (i < codeEnd && s[i] == ' ') i++; };
    auto word = [&] { int st = i; while (i < codeEnd && (IsIdentChar(s[i]) || s[i] == '.')) i++; return st; };

    skipSpace();
    int st = word();
    std::string w = Lower(s.substr(st, i - st));
    if (!w.empty() && i < codeEnd && s[i] == ':') {   // 標籤
        i++;
        if (i < codeEnd && s[i] == ':') i++;
        out.push_back({ st, i, ACCENT_DEFAULT });
        skipSpace();
        st = word();
        w = Lower(s.substr(st, i - st));
    }
    if (!w.empty()) {
        int save = i;
        skipSpace();
        int st2 = word();
        std::string w2 = Lower(s.substr(st2, i - st2));
        i = save;
        if (w == ".data" || w == ".code") out.push_back({ st, st + (int)w.size(), C_PURPLE });
        else if (w2 == "proc" || w2 == "endp") out.push_back({ st, codeEnd, ACCENT_DEFAULT });
        else {
            int op = LookupMnemonic(w);
            if (op == OP_CALL) out.push_back({ st, st + (int)w.size(), C_GREEN });
            else if (op >= OP_JMP && op <= OP_LOOPNE) out.push_back({ st, st + (int)w.size(), C_ORANGE });
            else if (op >= 0) out.push_back({ st, st + (int)w.size(), ACCENT_DEFAULT });
            else if (IsTypeWord(w2)) out.push_back({ st2, st2 + (int)w2.size(), C_PURPLE });   // 變數宣告
        }
    }
    if (codeEnd < n) out.push_back({ codeEnd, n, COMMENT_COLOR });
    return out;
}

static void DrawCodeLine(const std::string& s, float x, float y) {
    auto spans = Highlight(s);
    int pos = 0;
    auto draw = [&](int from, int to, Color c) {
        if (to <= from) return;
        DrawText(s.substr(from, to - from).c_str(), (int)(x + TextW(s.substr(0, from))), (int)y, FONT, c);
    };
    for (const auto& sp : spans) {
        draw(pos, sp.from, TEXT);
        draw(sp.from, sp.to, sp.c);
        pos = sp.to;
    }
    draw(pos, (int)s.size(), TEXT);
}

void DrawAsmLine(const std::string& s, float x, float y) { DrawCodeLine(s, x, y); }

static Vector2 s_caret{};
static bool s_caretVisible = false;
bool EditorCaret(Vector2& pos) { pos = s_caret; return s_caretVisible; }

void ProgramPanel(App& a, Rectangle r) {
    ClampCursor(a);
    char title[200];
    std::snprintf(title, sizeof title, "PROGRAM  %s%s", a.progSource.c_str(), a.dirty ? " *" : "");
    Panel(r, title);

    const int rowH = 22;
    const float top = r.y + 32;
    const int visible = (int)((r.height - 62) / rowH);
    const float tx = r.x + 66;                       // 程式文字的起點
    const int n = (int)a.src.size();
    const auto& code = a.prog.code;

    // 每一行對應哪一塊積木、第幾塊（只算會花時脈的）
    std::vector<int> lineBlock(n, -1), lineNum(n, 0);
    int num = 0;
    for (int i = 0; i < (int)code.size(); i++) {
        int li = code[i].line - 1;
        if (li < 0 || li >= n || !IsRealBlock(code[i])) continue;
        lineBlock[li] = i;
        lineNum[li] = ++num;
    }
    auto blockLine = [&](int bi) { return bi >= 0 && bi < (int)code.size() ? code[bi].line - 1 : -1; };
    int execLine  = (a.prepared && g_state.status <= ST_RUNNING) ? blockLine(g_state.vip) : -1;
    int faultLine = g_state.status == ST_FAULT ? blockLine(g_state.curIP) : -1;
    int errLine   = -1;
    if (!a.prepared && !a.prog.error.empty())
        errLine = a.prog.errorBlock >= 0 ? blockLine(a.prog.errorBlock) : a.prog.errorLine - 1;

    // ---- 捲動：執行中跟著目前那一行，編輯時跟著游標 ----
    int focus = -1;
    if (a.running || IsKeyPressed(KEY_F10) || IsKeyPressed(KEY_F9)) focus = execLine >= 0 ? execLine : faultLine;
    else if (a.showResult && faultLine >= 0) focus = faultLine;
    else if (a.scrollToCursor) focus = a.curLine;
    a.scrollToCursor = false;
    if (focus >= 0) {
        if (focus < a.progScroll) a.progScroll = focus;
        if (focus >= a.progScroll + visible) a.progScroll = focus - visible + 1;
    }
    if (Hover(r)) a.progScroll -= (int)GetMouseWheelMove() * 3;
    if (a.progScroll > n - visible) a.progScroll = n - visible;
    if (a.progScroll < 0) a.progScroll = 0;

    // ---- 滑鼠：點文字放游標、點左邊設中斷點 ----
    Rectangle area = { r.x + 2, top, r.width - 4, (float)(visible * rowH) };
    bool onComp = a.comp.open && CheckCollisionPointRec(GetMousePosition(), a.comp.rect);   // 點補全清單不算點程式
    if (!a.showResult && !onComp && Hover(area) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 m = GetMousePosition();
        int li = a.progScroll + (int)((m.y - top) / rowH);
        bool below = li >= n;
        if (below) li = n - 1;
        if (m.x < r.x + 26) {
            if (!below && lineBlock[li] >= 0) {
                a.srcBreak[li] = !a.srcBreak[li];
                ApplyBreakpoints(a);
            }
        } else {
            a.curLine = li;
            a.curCol = below ? (int)a.src[li].size() : ColFromX(a.src[li], m.x - tx);
            Moved(a);
        }
    }

    BeginScissorMode((int)r.x + 2, (int)top, (int)r.width - 4, visible * rowH);
    auto rowY = [&](int li) { return top + (li - a.progScroll) * rowH; };

    for (int li = a.progScroll; li < n && li < a.progScroll + visible; li++) {
        float y = rowY(li);
        Rectangle row = { r.x + 2, y - 1, r.width - 4, (float)rowH };
        if (li == execLine) DrawRectangleRec(row, { 90, 80, 20, 255 });
        else if (li == faultLine || li == errLine) DrawRectangleRec(row, { 110, 30, 36, 255 });
        else if (li == a.curLine) DrawRectangleRec(row, PANEL_HI);

        // 中斷點欄
        Rectangle gutter = { r.x + 2, y - 1, 24, (float)rowH };
        if (a.srcBreak[li] && lineBlock[li] >= 0) DrawCircle((int)r.x + 13, (int)y + 10, 6, C_RED);
        else if (Hover(gutter) && lineBlock[li] >= 0) DrawCircleLines((int)r.x + 13, (int)y + 10, 6, C_RED);
        if (li == execLine) DrawText(">", (int)r.x + 26, (int)y, FONT, C_YELLOW);

        // 積木編號
        if (lineNum[li]) {
            char numText[8];
            std::snprintf(numText, sizeof numText, "%2d", lineNum[li]);
            DrawText(numText, (int)r.x + 36, (int)y, FONT, DIM);
        }
        DrawCodeLine(a.src[li], li == faultLine ? tx + FxShake(a).x : tx, y);      // 出錯那一行跟著抖
    }

    // ---- 游標（閃爍；剛打字時一直亮）----
    s_caretVisible = false;
    if (!a.showResult && a.curLine >= a.progScroll && a.curLine < a.progScroll + visible) {
        s_caretVisible = true;
        s_caret = { tx + TextW(a.src[a.curLine].substr(0, a.curCol)) - 1, rowY(a.curLine) - 1 };
        double t = GetTime() - a.editTime;
        if (std::fmod(t, 1.0) < 0.6) {
            float cx = tx + TextW(a.src[a.curLine].substr(0, a.curCol)) - 1;
            DrawRectangle((int)cx, (int)rowY(a.curLine) - 1, 2, rowH - 2, C_YELLOW);
        }
    }

    // ---- 目前這塊如果是跳躍，畫一條線連到目標標籤 ----
    if (execLine >= 0 && g_state.vip < code.size()) {
        const Insn& in = code[g_state.vip].insn;
        if (IsJump(in) && in.dst.kind == OPK_LABEL && g_code[g_state.vip].dst.val < g_ninstr) {
            // UploadProgram 之後 g_code 裡的 val 已經是目標 IP（a.prog 裡還是標籤編號）
            int targetLine = blockLine(g_code[g_state.vip].dst.val);
            if (targetLine >= 0) {
                float y1 = rowY(execLine) + 10, y2 = rowY(targetLine) + 10;
                float xr = r.x + r.width - 24;
                JumpInfo jmp;
                const bool known = FxJumpInfo(a, jmp);          // 這一步不會跳（條件不成立）：箭頭畫成暗色
                Color c = known && !jmp.taken ? Color{ 110, 118, 140, 170 } : Color{ 255, 160, 60, 220 };
                DrawLineEx({ xr - 30, y1 }, { xr, y1 }, 2, c);
                DrawLineEx({ xr, y1 }, { xr, y2 }, 2, c);
                DrawLineEx({ xr, y2 }, { xr - 30, y2 }, 2, c);
                Tri({ xr - 34, y2 }, { xr - 24, y2 - 6 }, { xr - 24, y2 + 6 }, c);
            }
        }
    }
    EndScissorMode();

    DrawText("Ctrl+S save  Ctrl+Z undo  F8 solution", (int)r.x + 10,
             (int)(r.y + r.height) - 24, FONT, { 70, 82, 110, 255 });
}

// 自動存檔：停止打字一段時間後存（main.cpp 每幀呼叫 EditorKeyboard 之後）
void EditorAutosave(App& a) {
    if (a.dirty && GetTime() - a.editTime > AUTOSAVE_DELAY) SaveProgram(a);
}
