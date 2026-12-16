// =============================================================================
//  main.cpp — AwaySoMuch 主程式：視窗、主迴圈、畫面切換、執行控制
//
//  每一幀：處理輸入 →（Run 中）呼叫組語的 Core_Step → 讀 g_state 把畫面畫出來。
//  C++ 這邊不做任何遊戲規則判定，規則全部在 asm/ 裡。
//
//  快捷鍵：F5 Run/Pause  F10 Step  F9 Step Back  F4 Reset  F1 提示書  F3 音效開關
//          F6 重新讀程式檔  F8 讀解答（demo 用）  F11 主控台印 CPU 狀態  F12 解鎖全部關卡
//          程式區直接打字（編輯器的按鍵見 editor.cpp）
// =============================================================================
#include "game.h"
#include "ui.h"
#include "util.h"
#include "rlgl.h"
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <map>
#include <cmath>

static const int   SPEEDS[4] = { 4, 8, 16, 32 };      // 每秒幾步
static const size_t HISTORY_MAX = 20000;

static void OpenHints(App& a);            // 提示書（定義在關卡畫面那一段）

// ============================================================================
//  執行控制
// ============================================================================
void SetMessage(App& a, const std::string& msg, bool error) {
    a.message = msg;
    a.messageError = error;
}

// 每次 Run / Reset 都換一個鎖值（只影響 lock: random 的關卡），讓密碼不能寫死
static uint32_t s_lockSeed = (uint32_t)std::time(nullptr);

static void LoadLevelDef(App& a) {
    const LevelInfo& lv = a.set.levels[a.cur];
    g_level = lv.def;
    ApplyVariant(lv, g_level, a.variant);
    RollLock(lv, g_level, ++s_lockSeed);
}

// variant: 的關卡過關時，其他地圖也要能過：用同一個程式（已經上傳）在每張地圖上跑一次。
// 回傳第一張過不了的地圖（-1 = 全部都過）。跑完把狀態還原成剛過關的樣子
static int FirstFailingVariant(App& a) {
    const LevelInfo& lv = a.set.levels[a.cur];
    int n = lv.VariantCount();
    if (n <= 1) return -1;
    GameState savedState = g_state;
    LevelDef savedLevel = g_level;
    int failed = -1;
    for (int k = 0; k < n && failed < 0; k++) {
        if (k == a.variant) continue;
        g_level = lv.def;
        ApplyVariant(lv, g_level, k);
        RollLock(lv, g_level, ++s_lockSeed);
        Core_Reset();
        int guard = 0;
        while (g_state.status <= ST_RUNNING && guard++ < 200000) Core_Step();
        if (g_state.status != ST_WON) failed = k;
    }
    g_level = savedLevel;
    g_state = savedState;
    return failed;
}

// ---------------------------------------------------------------- 幽靈回放
// saves/<關卡 id>.ghost<地圖>：第一行 clocks <n>，之後一行一塊 <x> <y> <方向>
static std::string GhostPath(const App& a) { return "saves/" + a.set.levels[a.cur].id + ".ghost" + std::to_string(a.variant); }

static void LoadGhost(App& a) {
    a.ghost.clear();
    a.ghostClocks = 0;
    std::string text;
    if (!ReadTextFile(GhostPath(a), text)) return;
    for (auto& raw : SplitLines(text)) {
        auto w = SplitWords(raw);
        if (w.size() == 2 && w[0] == "clocks") { a.ghostClocks = std::atoi(w[1].c_str()); continue; }
        if (w.size() == 3) a.ghost.push_back({ (int16_t)std::atoi(w[0].c_str()), (int16_t)std::atoi(w[1].c_str()), (uint8_t)std::atoi(w[2].c_str()) });
    }
}

// 過關：比幽靈快（或還沒有幽靈）就換成這次的路線
static void MaybeSaveGhost(App& a) {
    if (a.noSave || a.runPath.empty()) return;
    if (!a.ghost.empty() && a.ghostClocks > 0 && (int)g_state.clocks >= a.ghostClocks) return;
    std::string s = "clocks " + std::to_string(g_state.clocks) + "\n";
    for (auto& p : a.runPath) s += std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.dir) + "\n";
    std::filesystem::create_directories(std::filesystem::path(GhostPath(a)).parent_path());
    WriteTextFile(GhostPath(a), s);
    a.ghost = a.runPath;
    a.ghostClocks = (int)g_state.clocks;
}

// ---------------------------------------------------------------- 每日挑戰
// 今天的關卡（第一次問的時候從破過的關卡抽一關，記在存檔裡，同一天不會換）；還沒破過任何關卡 = -1
int TodayDailyLevel(App& a) {
    int today = TodayDate();
    if (a.progress.dailyDate != today || a.set.Find(a.progress.dailyId) < 0) {
        int li = DailyLevel(a.set, a.progress, today);
        if (li < 0) return -1;
        a.progress.dailyDate = today;
        a.progress.dailyId = a.set.levels[li].id;
        SaveAppProgress(a);
    }
    return a.set.Find(a.progress.dailyId);
}

// 讓地圖顯示關卡初始狀態（程式有錯時也要看得到地圖）
static void ResetWorldOnly(App& a) {
    LoadLevelDef(a);
    g_ninstr = g_nvars = g_ninit = g_nlabels = 0;
    Core_Assemble();
    Core_Reset();
}

// 編輯器改了程式：停止執行、地圖回到初始狀態（等按 Run / Step 再組譯）
void ProgramChanged(App& a) {
    FxReset(a);
    a.prepared = false;
    a.running = false;
    a.history.clear();
    a.runPath.clear();
    a.showResult = false;
    ResetWorldOnly(a);
    SetMessage(a, "F5 Run   F10 Step   (auto-saves when you stop typing)");
}

bool PrepareProgram(App& a) {
    FxReset(a);
    a.prepared = false;
    a.running = false;
    a.history.clear();
    a.runPath.clear();
    a.showResult = false;
    const LevelInfo& lv = a.set.levels[a.cur];
    LoadLevelDef(a);
    LoadGhost(a);
    SaveIfDirty(a);
    ReparseProgram(a);                  // BuildProgram 會改動 prog（拿掉常數行），所以每次都從原始碼重新切

    if (!BuildProgram(a.prog)) {
        ResetWorldOnly(a);
        SetMessage(a, "Line " + std::to_string(a.prog.errorLine) + ": " + a.prog.error, true);
        return false;
    }
    int eb;
    std::string why = CheckAllowed(lv, a.prog, eb);
    if (!why.empty()) {
        a.prog.error = why;
        a.prog.errorBlock = eb;
        ResetWorldOnly(a);
        SetMessage(a, why, true);
        return false;
    }
    if (UploadProgram(a.prog) != ASM_OK) {          // 組語的 Core_Assemble
        ResetWorldOnly(a);
        SetMessage(a, "Line " + std::to_string(a.prog.errorLine) + ": " + a.prog.error, true);
        return false;
    }
    Core_Reset();
    a.prepared = true;
    SetMessage(a, "Ready. F5 Run, F10 Step");
    return true;
}

void SaveAppProgress(App& a) {
    if (a.noSave) return;
    std::filesystem::create_directories("saves");
    SaveProgress(PROGRESS_PATH, a.progress);
}

static void OnFinished(App& a) {
    a.running = false;
    a.showResult = true;
    if (g_state.status == ST_WON) {
        int bad = FirstFailingVariant(a);
        if (bad >= 0) {
            // 這張地圖過了，但別張過不了：換到那張地圖讓玩家看哪裡出錯
            int n = a.set.levels[a.cur].VariantCount(), was = a.variant;
            std::string word = a.set.levels[a.cur].VariantWord();
            a.variant = bad;
            a.showResult = false;
            PrepareProgram(a);
            SetMessage(a, word + " " + std::to_string(was + 1) + " OK, but " + Lower(word) + " " + std::to_string(bad + 1) + "/" +
                          std::to_string(n) + " fails. Try it here.", true);
            return;
        }
        a.failCount = 0;
        a.sameFaultCount = 0;
        if (!a.noSave) {
            std::filesystem::create_directories("saves");
            if (FILE* pf = std::fopen("saves/playtest.csv", "a")) {
                std::fprintf(pf, "%s,WIN,OK,%d,%u,%d\n", a.set.levels[a.cur].id.c_str(), g_blockCount, g_state.clocks, g_state.stars);
                std::fclose(pf);
            }
        }
        const LevelInfo& lv = a.set.levels[a.cur];
        std::string text;
        for (auto& l : a.src) text += l + "\n";
        a.lastBadges = EarnedBadges(lv, text, g_blockCount, (int)g_state.clocks);
        if (a.lastBadges) a.progress.badges[lv.id] |= a.lastBadges;
        a.dailyJustDone = false;
        if (!lv.custom && g_state.stars == 3 && TodayDailyLevel(a) == a.cur && !a.progress.daily.count(TodayDate())) {
            a.progress.daily.insert(TodayDate());
            a.dailyJustDone = true;
        }
        a.scoreCode = MakeScoreCode(lv.id, g_blockCount, (int)g_state.clocks, g_state.stars, a.lastBadges);
        RecordWin(a.progress, lv.id, g_state.stars, g_blockCount, (int)g_state.clocks);
        SaveAppProgress(a);
        MaybeSaveGhost(a);
        SetMessage(a, "Level clear!");
        FxFinish(a);
    } else {
        a.failCount++;
        if (g_state.fault == a.lastFault) a.sameFaultCount++;
        else { a.lastFault = g_state.fault; a.sameFaultCount = 1; }
        if (!a.noSave) {
            std::filesystem::create_directories("saves");
            if (FILE* pf = std::fopen("saves/playtest.csv", "a")) {
                std::fprintf(pf, "%s,FAULT,%s,%d,%u,0\n", a.set.levels[a.cur].id.c_str(), FaultName(g_state.fault), g_blockCount, g_state.clocks);
                std::fclose(pf);
            }
        }
        std::string detail = OutputFaultDetail();
        SetMessage(a, detail.empty() ? std::string("CPU exception: ") + FaultName(g_state.fault) : detail, true);
        FxFinish(a);
    }
}

void StepOnce(App& a) {
    if (!a.prepared && !PrepareProgram(a)) return;
    if (g_state.status >= ST_WON) return;
    if (a.history.size() >= HISTORY_MAX) a.history.pop_front();   // deque：丟最舊的一步不用搬資料
    a.history.push_back(g_state);                    // Step Back = 把這份蓋回去
    const bool animate = a.running || a.fxFreeze >= 0;          // Run 才補間；按 Step 直接到定位
    int st = Core_Step();
    a.runPath.push_back({ (int16_t)g_state.rx, (int16_t)g_state.ry, g_state.rdir });
    FxStep(a, a.history.back(), animate, 1.0f / SPEEDS[a.speed], a.stepTimer);
    if (st >= ST_WON) OnFinished(a);
}

void StepBack(App& a) {
    if (a.history.empty()) return;
    FxReset(a);
    g_state = a.history.back();
    a.history.pop_back();
    if (!a.runPath.empty()) a.runPath.pop_back();
    a.running = false;
    a.showResult = false;
    SetMessage(a, "Stepped back to clock " + std::to_string(g_state.clocks));
}

void ResetRun(App& a) {
    PrepareProgram(a);
    a.progScroll = 0;
    ResetMapCamera(a);                  // 回到整張地圖
}

// fallbackToDefault：進關卡時用（沒有存檔就給預設程式）；否則是 F6 / F8，可以 Ctrl+Z 回到原本的程式
static void LoadProgramFile(App& a, const std::string& path, bool fallbackToDefault) {
    std::string text;
    if (ReadTextFile(path, text)) a.progSource = path;
    else if (fallbackToDefault) {
        const std::string& starter = a.set.levels[a.cur].starter;     // 關卡檔的 code:（入門關卡的骨架）
        text = starter.empty() ? DefaultProgramText() : starter;
        a.progSource = "(new program)";
    }
    else { SetMessage(a, "No file " + path, true); return; }
    SetProgramText(a, text, !fallbackToDefault);
    PrepareProgram(a);
}

void EnterLevel(App& a, int index) {
    SaveIfDirty(a);                     // 先把上一關的程式存起來
    a.cur = index;
    MapOnEnterLevel(a, index);          // 世界地圖：CodeBot 回來時站在這一關
    a.screen = Screen::Level;
    a.hintsShown = 0;
    a.progScroll = 0;
    a.memScroll = 0;
    a.speed = 0;
    a.showHints = false;
    a.showBrief = false;
    a.showSkills = false;
    a.failCount = 0;
    a.lastFault = 0;
    a.sameFaultCount = 0;
    a.tutorialStep = (a.set.levels[index].id == "main/tutorial" && !a.noSave && !a.progress.seen.count("tutorial_tour")) ? 0 : -1;
    a.comp = Completion{};
    ResetMapCamera(a);
    a.variant = (int)(++s_lockSeed % (uint32_t)a.set.levels[index].VariantCount());   // 變體地圖：每次進關卡隨機一張
    LoadProgramFile(a, SavePath(a.set.levels[index]), true);
    OpenBriefing(a);                    // 任務說明 + 這關的新指令和範例
    MaybeSeriesIntro(a, a.set.levels[index].series);   // 第一次進這個系列：標題過場（蓋在簡報上面）
}

// 系列配色：關卡畫面用關卡所屬系列的主題，其他畫面（標題、選關、結局）用預設
static void ApplyTheme(const App& a) {
    if (a.screen == Screen::Level && a.fatal.empty()) ui::SetTheme(a.set.series[a.set.levels[a.cur].series].color);
    else ui::ResetTheme();
}

// ============================================================================
//  關卡畫面
// ============================================================================
static bool IsBreakpoint(const App& a, int ip) {
    return ip >= 0 && ip < (int)a.prog.code.size() && a.prog.code[ip].breakpoint;
}

// 程式區游標所在（或剛打完）的那個字；byte / word 後面接 ptr 就當成一個字（Ctrl+F2 查說明用）
static std::string WordAtCursor(const App& a) {
    if (a.src.empty() || a.curLine < 0 || a.curLine >= (int)a.src.size()) return "";
    const std::string& s = a.src[a.curLine];
    int st = std::min(a.curCol, (int)s.size()), en = st;
    while (st > 0 && IsIdentChar(s[st - 1])) st--;
    while (en < (int)s.size() && IsIdentChar(s[en])) en++;
    if (st > 0 && s[st - 1] == '.') st--;              // .data / .code
    std::string w = s.substr(st, en - st);
    std::string l = Lower(w);
    if ((l == "byte" || l == "word") && Lower(s.substr(en, 4)) == " ptr") w += " ptr";
    return w;
}

static void UpdateLevel(App& a) {
    // ---- 快捷鍵 ----
    // Esc：補全清單開著時只關清單（EditorKeyboard 裡處理），不離開關卡
    if (IsKeyPressed(KEY_ESCAPE) && !a.comp.open) { SaveIfDirty(a); a.screen = Screen::LevelSelect; a.running = false; return; }

    // ---- 程式區打字（沒有用字母當快捷鍵，所以編輯器一直有鍵盤焦點）----
    EditorKeyboard(a);
    EditorAutosave(a);

    // ---- 地圖面板：滾輪縮放、拖曳、雙擊 / FIT 回到整張地圖 ----
    UpdateMapCamera(a, RECT_MAP);

    if (IsKeyPressed(KEY_F5)) {
        if (a.running) a.running = false;
        else if (a.prepared || PrepareProgram(a)) { a.running = g_state.status <= ST_RUNNING; a.skipBreakpointOnce = true; }
    }
    if (IsKeyPressed(KEY_F10) || IsKeyPressedRepeat(KEY_F10)) { a.running = false; StepOnce(a); }
    if (IsKeyPressed(KEY_F9) || IsKeyPressedRepeat(KEY_F9)) StepBack(a);
    if (IsKeyPressed(KEY_F4)) ResetRun(a);
    if (IsKeyPressed(KEY_F6)) LoadProgramFile(a, a.progSource == "(new program)" ? SavePath(a.set.levels[a.cur]) : a.progSource, false);
    if (IsKeyPressed(KEY_F8)) LoadProgramFile(a, SolutionPath(a.set.levels[a.cur]), false);
    if (IsKeyPressed(KEY_F11)) { std::fflush(stdout); Core_DumpState(); }
    if (IsKeyPressed(KEY_F1)) OpenHints(a);
    if (IsKeyPressed(KEY_F2)) {
        if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) OpenSkillTreeAt(a, WordAtCursor(a));
        else OpenSkillTree(a, true);
    }

    // ---- Run：依速度每秒執行固定步數，遇到中斷點停下 ----
    if (a.running) {
        a.stepTimer += GetFrameTime();
        float interval = 1.0f / SPEEDS[a.speed];
        int guard = 0;
        while (a.running && a.stepTimer >= interval && guard++ < 64) {
            a.stepTimer -= interval;
            if (!a.skipBreakpointOnce && IsBreakpoint(a, g_state.vip)) {
                a.running = false;
                SetMessage(a, "Breakpoint");
                break;
            }
            a.skipBreakpointOnce = false;
            StepOnce(a);
        }
    } else {
        a.stepTimer = 0;
    }
}

static void DrawTopBar(const App& a) {
    const LevelInfo& lv = a.set.levels[a.cur];
    DrawRectangleRec(RECT_TOPBAR, ui::PANEL_HI);
    char title[128];
    std::snprintf(title, sizeof title, "%s  %s", lv.code.c_str(), ui::Tr(lv.title.c_str()));
    DrawText(title, 16, 12, ui::FONT, ui::SeriesColor(a.set.series[lv.series].color));
    int x = 32 + MeasureText(title, ui::FONT);
    // 放不下的任務說明就慢慢往左捲：停 3 秒 → 捲到結尾 → 停 3 秒 → 跳回開頭（完整內容也在 Intro 簡報裡）
    int avail = SCREEN_W - x - 16, w = MeasureText(lv.text.c_str(), ui::FONT);
    if (w <= avail) { DrawText(lv.text.c_str(), x, 12, ui::FONT, ui::TEXT); return; }
    const float PAUSE = 3.0f, SPEED = 40.0f;
    float over = (float)(w - avail), run = over / SPEED;
    float t = std::fmod((float)GetTime(), PAUSE + run + PAUSE);
    float off = t < PAUSE ? 0.0f : t < PAUSE + run ? (t - PAUSE) * SPEED : over;
    BeginScissorMode(x, 0, avail, (int)RECT_TOPBAR.height);
    DrawText(lv.text.c_str(), x - (int)off, 12, ui::FONT, ui::TEXT);
    EndScissorMode();
}

static void DrawControls(App& a) {
    Rectangle r = RECT_CONTROLS;
    float x = r.x, y = r.y + 4, h = 38;
    auto btn = [&](const char* label, float w, bool enabled = true, bool active = false) {
        Rectangle b = { x, y, w, h };
        x += w + 8;
        return ui::Button(b, label, enabled, active);
    };
    bool done = g_state.status >= ST_WON;
    if (btn(a.running ? "Pause" : "Run", 90, !done, a.running)) {
        if (a.running) a.running = false;
        else if (a.prepared || PrepareProgram(a)) { a.running = g_state.status <= ST_RUNNING; a.skipBreakpointOnce = true; }
    }
    if (btn("Step", 80, !done)) { a.running = false; StepOnce(a); }
    if (btn("Back", 80, !a.history.empty())) StepBack(a);
    if (btn("Reset", 80)) ResetRun(a);
    char speed[16];
    std::snprintf(speed, sizeof speed, "%dx", 1 << a.speed);
    if (btn(speed, 56)) a.speed = (a.speed + 1) % 4;
    if (btn("Intro", 70)) OpenBriefing(a);
    {
        bool stuck = (a.failCount >= 5 || a.sameFaultCount >= 3) && !a.showHints;
        Rectangle hb = { x, y, 70, h };
        if (btn("Hint", 70)) OpenHints(a);
        if (stuck && std::fmod(GetTime(), 0.8) < 0.45) DrawRectangleLinesEx(hb, 3.0f, ui::C_YELLOW);
    }
    if (btn("Skills", 76)) OpenSkillTree(a, true);
    if (btn("Menu", 70)) { SaveIfDirty(a); a.screen = Screen::LevelSelect; a.running = false; }

    // 訊息
    x += 8;
    std::string msg = a.message;
    while (!msg.empty() && MeasureText(msg.c_str(), ui::FONT) > r.x + r.width - x) msg.pop_back();
    DrawText(msg.c_str(), (int)x, (int)(y + 9), ui::FONT, a.messageError ? ui::C_RED : ui::DIM);
}

// ============================================================================
//  提示書：一次多翻開一條提示，翻過的都留在畫面上（長提示會自動換行）
// ============================================================================
static bool s_hintsJustOpened = false;     // 打開那一幀的 F1 不要又翻下一條

static void OpenHints(App& a) {
    s_hintsJustOpened = true;
    const auto& hints = a.set.levels[a.cur].hints;
    if (a.hintsShown == 0 && !hints.empty()) a.hintsShown = 1;
    a.showHints = true;
    a.running = false;
}

static void DrawHintBook(App& a) {
    const LevelInfo& lv = a.set.levels[a.cur];
    const auto& hints = lv.hints;
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.55f));
    Rectangle box = { SCREEN_W / 2.0f - 400, 90, 800, 600 };
    ui::Panel(box, nullptr);
    DrawRectangleLinesEx(box, 3, ui::C_YELLOW);
    int cx = (int)(box.x + box.width / 2);
    ui::TextCentered("HINT BOOK", cx, (int)box.y + 20, 36, ui::C_YELLOW);
    char sub[128];
    std::snprintf(sub, sizeof sub, "%s   -   hint %d / %d", ui::Tr(lv.title.c_str()), a.hintsShown, (int)hints.size());
    ui::TextCentered(sub, cx, (int)box.y + 64, ui::FONT, ui::DIM);

    const int LINE_H = 26, GAP = 12;
    int x = (int)box.x + 36, y = (int)box.y + 100, maxW = (int)box.width - 72 - 40;
    int bottom = (int)(box.y + box.height) - 84;
    if (hints.empty()) DrawText("No hints for this level.", x, y, ui::FONT, ui::DIM);
    int shown = a.hintsShown < (int)hints.size() ? a.hintsShown : (int)hints.size();
    std::vector<std::vector<std::string>> wrapped(shown);
    for (int i = 0; i < shown; i++) wrapped[i] = ui::WrapText(hints[i], maxW, ui::FONT);
    // 放不下的時候，從最新的一條往回放，最前面的提示先藏起來
    int first = shown, used = 0;
    while (first > 0) {
        int h = (int)wrapped[first - 1].size() * LINE_H + GAP;
        if (used + h > bottom - y - (first > 1 ? LINE_H : 0) && first < shown) break;
        used += h;
        first--;
    }
    if (first > 0) {
        char more[64];
        std::snprintf(more, sizeof more, "(hints 1-%d hidden to make room)", first);
        DrawText(more, x, y, ui::FONT, ui::DIM);
        y += LINE_H + GAP;
    }
    for (int i = first; i < shown; i++) {
        bool latest = i == shown - 1;
        char num[8];
        std::snprintf(num, sizeof num, "%d.", i + 1);
        DrawText(num, x, y, ui::FONT, latest ? ui::C_YELLOW : ui::DIM);
        for (auto& line : wrapped[i]) {
            DrawText(line.c_str(), x + 40, y, ui::FONT, latest ? ui::TEXT : ui::DIM);
            y += LINE_H;
        }
        y += GAP;
    }

    bool more = a.hintsShown < (int)hints.size();
    bool keys = !s_hintsJustOpened;
    s_hintsJustOpened = false;
    float by = box.y + box.height - 70;
    if (ui::Button({ box.x + 150, by, 230, 44 }, more ? "Next hint (F1)" : "No more hints", more) ||
        (more && keys && IsKeyPressed(KEY_F1))) a.hintsShown++;
    if (ui::Button({ box.x + 420, by, 230, 44 }, "Close (Esc)") || (keys && IsKeyPressed(KEY_ESCAPE))) a.showHints = false;
}

static int TotalCleared(const App& a) {
    int n = 0;
    for (auto& lv : a.set.levels) if (!lv.custom && a.progress.Stars(lv.id) > 0) n++;
    return n;
}

// 結算視窗的分數分布：班級成績檔（saves/class.txt）裡這關每個人最好的積木數，畫成長條圖，標出自己在哪一格
static void DrawScoreChart(const App& a, Rectangle r) {
    const LevelInfo& lv = a.set.levels[a.cur];
    std::map<std::string, int> best;                    // 名字 → 最少積木
    for (auto& e : LoadClassScores("saves/class.txt"))
        if (e.id == lv.id && (best[e.name] == 0 || e.blocks < best[e.name])) best[e.name] = e.blocks;
    int cx = (int)(r.x + r.width / 2);
    if (best.empty()) {
        ui::TextCentered("Class scores: none yet for this level.", cx, (int)r.y + 18, ui::FONT, ui::DIM);
        ui::TextCentered("Copy Code, collect your class's codes in saves/class.txt.", cx, (int)r.y + 46, ui::FONT, ui::DIM);
        return;
    }
    int lo = (int)g_blockCount, hi = (int)g_blockCount;
    for (auto& kv : best) { lo = std::min(lo, kv.second); hi = std::max(hi, kv.second); }
    int bins = std::min(12, hi - lo + 1), per = (hi - lo) / bins + 1;
    std::vector<int> count(bins);
    for (auto& kv : best) count[std::min(bins - 1, (kv.second - lo) / per)]++;
    int mine = std::min(bins - 1, ((int)g_blockCount - lo) / per), top = *std::max_element(count.begin(), count.end());
    char head[96];
    std::snprintf(head, sizeof head, "Class: %d player(s), blocks %d - %d", (int)best.size(), lo, hi);
    DrawText(head, (int)r.x, (int)r.y, ui::FONT, ui::DIM);
    float bw = (r.width - 140) / bins, baseY = r.y + r.height - 4, maxH = r.height - 34;
    for (int k = 0; k < bins; k++) {
        float h = top ? maxH * count[k] / top : 0;
        Rectangle bar = { r.x + 130 + k * bw + 2, baseY - std::max(h, 2.0f), bw - 4, std::max(h, 2.0f) };
        DrawRectangleRec(bar, k == mine ? ui::C_GREEN : Fade(ui::ACCENT, 0.55f));
    }
    DrawText("you", (int)(r.x + 130 + mine * bw + bw / 2 - MeasureText("you", 16) / 2.0f), (int)baseY + 2, 16, ui::C_GREEN);
    int better = 0;
    for (auto& kv : best) if (kv.second < (int)g_blockCount) better++;
    char rank[48];
    std::snprintf(rank, sizeof rank, "#%d of %d", better + 1, (int)best.size() + (best.count("you") ? 0 : 1));
    DrawText(rank, (int)r.x, (int)r.y + 34, 30, ui::C_GREEN);
}

static void DrawResult(App& a) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.55f));
    bool won = g_state.status == ST_WON;
    Rectangle box = won ? Rectangle{ SCREEN_W / 2.0f - 300, SCREEN_H / 2.0f - 235, 600, 470 }
                        : Rectangle{ SCREEN_W / 2.0f - 280, SCREEN_H / 2.0f - 170, 560, 300 };
    ui::Panel(box, nullptr);
    DrawRectangleLinesEx(box, 3, won ? ui::C_GREEN : ui::C_RED);
    int cx = (int)(box.x + box.width / 2);
    const LevelInfo& lv = a.set.levels[a.cur];
    if (won) {
        ui::TextCentered("LEVEL CLEAR", cx, (int)box.y + 20, 40, ui::C_GREEN);
        for (int i = 0; i < 3; i++) {
            // 拿到的星星一顆一顆跳出來（還沒輪到的先畫成空的）
            Vector2 c = { (float)cx - 70 + i * 70, box.y + 100 };
            float k = i < g_state.stars ? FxStarScale(a, i) : 0;
            ui::Star(c, 26, false);
            if (k > 0) ui::Star(c, 26 * k, true);
        }
        char line[128];
        std::snprintf(line, sizeof line, "Blocks  %d   (star at <= %d)", g_blockCount, lv.def.starBlocks);
        ui::TextCentered(line, cx, (int)box.y + 140, ui::FONT, ui::TEXT);
        std::snprintf(line, sizeof line, "Clocks  %u   (star at <= %d)", g_state.clocks, lv.def.starClocks);
        ui::TextCentered(line, cx, (int)box.y + 166, ui::FONT, ui::TEXT);
        int y = (int)box.y + 196;
        if (!lv.badges.empty()) {                       // 徽章：這次拿到的亮綠色，沒拿到的暗的
            auto it = a.progress.badges.find(lv.id);
            int ever = it == a.progress.badges.end() ? 0 : it->second;
            std::string s;
            for (size_t k = 0; k < lv.badges.size(); k++) {
                bool now = a.lastBadges >> k & 1, before = ever >> k & 1;
                std::string one = "[" + std::string(now ? "BADGE" : before ? "got before" : "locked") + "] " + lv.badges[k].name + " (" + BadgeRule(lv.badges[k]) + ")";
                ui::TextCentered(one.c_str(), cx, y, ui::FONT, now ? ui::C_GREEN : ui::DIM);
                y += 24;
            }
        }
        if (a.dailyJustDone) {
            std::string d = "Daily challenge done!  Streak: " + std::to_string(DailyStreak(a.progress, TodayDate())) + " day(s)";
            ui::TextCentered(d.c_str(), cx, y, ui::FONT, ui::C_YELLOW);
            y += 24;
        }
        DrawScoreChart(a, { box.x + 30, std::max((float)y + 6, box.y + 250), box.width - 60, 120 });
        int next = a.set.Next(a.cur);   // 同系列的下一關；系列最後一關 → 回選關（全部破完 → 結尾畫面）
        bool allDone = next < 0 && !lv.custom && TotalCleared(a) == a.set.StoryCount();
        const char* label = next >= 0 ? "Next Level" : allDone ? "Finish" : lv.custom ? "Back" : "Series Clear";
        float by = box.y + box.height - 62;
        if (ui::Button({ box.x + 24, by, 180, 44 }, label) || IsKeyPressed(KEY_ENTER)) {
            if (next >= 0) { EnterLevel(a, next); MaybeMidSeriesCutscene(a, a.cur); }
            else if (lv.custom) { a.screen = Screen::LevelSelect; a.showCustom = true; }
            else {
                a.screen = allDone ? Screen::Ending : Screen::LevelSelect;
                OpenSeriesEnding(a, lv.series);   // 系列全破了：先播 ending: 台詞，關掉後就是上面那個畫面
            }
        }
        if (ui::Button({ box.x + 210, by, 180, 44 }, "Stay")) a.showResult = false;
        if (ui::Button({ box.x + 396, by, 180, 44 }, "Copy Code") || IsKeyPressed(KEY_C)) {
            SetClipboardText(a.scoreCode.c_str());
            SetMessage(a, "Score code copied: " + a.scoreCode);
        }
    } else {
        ui::TextCentered("CPU EXCEPTION", cx, (int)box.y + 24, 40, ui::C_RED);
        ui::TextCentered(FaultName(g_state.fault), cx, (int)box.y + 76, 30, ui::C_YELLOW);
        std::string detail = OutputFaultDetail();
        if (!detail.empty()) ui::TextCentered(detail.c_str(), cx, (int)box.y + 116, ui::FONT, ui::TEXT);
        int ip = g_state.curIP;
        std::string at = ip < (int)a.prog.code.size()
            ? "at block " + std::to_string(ip + 1) + ":  " + a.prog.code[ip].text
            : "at the end of the program";
        ui::TextCentered(at.c_str(), cx, (int)box.y + 148, ui::FONT, detail.empty() ? ui::TEXT : ui::DIM);
        char line[64];
        std::snprintf(line, sizeof line, "clock %u", g_state.clocks);
        ui::TextCentered(line, cx, (int)box.y + 176, ui::FONT, ui::DIM);
        if (ui::Button({ box.x + 30, box.y + 236, 160, 44 }, "Step Back")) StepBack(a);
        if (ui::Button({ box.x + 200, box.y + 236, 160, 44 }, "Reset")) ResetRun(a);
        if (ui::Button({ box.x + 370, box.y + 236, 160, 44 }, "Close")) a.showResult = false;
    }
}

static void DrawTutorialOverlay(App& a) {
    struct TourStep { Rectangle target; const char* title; const char* body; };
    static const TourStep steps[5] = {
        { RECT_MAP, "1/5  MAP", "Guide CodeBot (@) to the glowing CPU socket (E)." },
        { RECT_PROGRAM, "2/5  PROGRAM EDITOR", "Type real x86 MASM here, e.g. call Forward." },
        { RECT_REGS, "3/5  REGISTERS & FLAGS", "Watch AX, CX, ZF, CF, and clock budget update live." },
        { { RECT_CONTROLS.x, RECT_CONTROLS.y, 178, RECT_CONTROLS.height }, "4/5  RUN & STEP", "Press F5 to Run continuously or F10 to Step one block." },
        { { RECT_CONTROLS.x + 410, RECT_CONTROLS.y, 240, RECT_CONTROLS.height }, "5/5  HINT & SKILLS", "Stuck? Press F1 for Hints or F2 to open the Skill Tree." },
    };
    int s = a.tutorialStep;
    if (s < 0 || s >= 5) return;
    Rectangle r = steps[s].target;
    Color dim = Fade(BLACK, 0.65f);
    DrawRectangle(0, 0, SCREEN_W, (int)r.y, dim);
    DrawRectangle(0, (int)(r.y + r.height), SCREEN_W, SCREEN_H - (int)(r.y + r.height), dim);
    DrawRectangle(0, (int)r.y, (int)r.x, (int)r.height, dim);
    DrawRectangle((int)(r.x + r.width), (int)r.y, SCREEN_W - (int)(r.x + r.width), (int)r.height, dim);
    DrawRectangleLinesEx(r, 3, ui::ACCENT);

    float bx = r.x + r.width / 2 - 260;
    if (bx < 20) bx = 20;
    if (bx + 520 > SCREEN_W - 20) bx = SCREEN_W - 540;
    float by = (r.y + r.height + 140 < SCREEN_H) ? (r.y + r.height + 16) : (r.y - 136);
    Rectangle box = { bx, by, 520, 120 };
    ui::Panel(box, nullptr);
    DrawRectangleLinesEx(box, 2, ui::ACCENT);
    DrawText(steps[s].title, (int)box.x + 18, (int)box.y + 14, ui::FONT, ui::C_YELLOW);
    for (auto& line : ui::WrapText(steps[s].body, (int)box.width - 36, ui::FONT)) {
        DrawText(line.c_str(), (int)box.x + 18, (int)box.y + 44, ui::FONT, ui::TEXT);
        break;
    }
    DrawText("Click or Enter: Next     Esc: Skip tour", (int)box.x + 18, (int)box.y + 88, 16, ui::DIM);

    if (IsKeyPressed(KEY_ESCAPE)) {
        a.tutorialStep = -1;
        a.progress.seen.insert("tutorial_tour");
        SaveAppProgress(a);
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        a.tutorialStep++;
        if (a.tutorialStep >= 5) {
            a.tutorialStep = -1;
            a.progress.seen.insert("tutorial_tour");
            SaveAppProgress(a);
        }
    }
}

static void DrawLevel(App& a) {
    if (a.showSkills) { DrawSkillTree(a); return; }
    DrawTopBar(a);
    DrawMapPanel(a, RECT_MAP);
    ProgramPanel(a, RECT_PROGRAM);
    DrawRegisterPanel(a, RECT_REGS);
    // 有輸入或輸出的關卡：記憶體面板上面讓出一條放 I/O 紙帶
    Rectangle mem = RECT_MEMORY;
    if (float h = IoTapeHeight()) {
        DrawIoTape({ mem.x, mem.y, mem.width, h });
        mem.y += h + 6;
        mem.height -= h + 6;
    }
    DrawMemoryPanel(a, mem);
    FxDrawFlow(a, RECT_REGS, { RECT_MEMORY.x, RECT_MEMORY.y, RECT_MEMORY.width, IoTapeHeight() }, mem);
    DrawControls(a);
    if (!a.showResult && !a.showBrief && !a.showHints) DrawCompletion(a);
    else a.comp.open = false;
    if (a.showResult) { if (FxDone(a)) DrawResult(a); }       // 演出播完才跳出結算視窗
    else if (a.showBrief) DrawBriefing(a);
    else if (a.showHints) DrawHintBook(a);
    else if (a.tutorialStep >= 0 && !a.cut.open) DrawTutorialOverlay(a);
}

// ============================================================================
//  標題、選關、結局
// ============================================================================
static void DrawTitle(App& a) {
    double t = GetTime();
    // 背景：電路板線條
    for (int y = 0; y < SCREEN_H; y += 40) DrawLine(0, y, SCREEN_W, y, ui::PCB);
    for (int x = 0; x < SCREEN_W; x += 40) DrawLine(x, 0, x, SCREEN_H, ui::PCB);
    ui::TextCentered("AwaySoMuch", SCREEN_W / 2, 220, 100, ui::ACCENT);
    ui::TextCentered("Program a robot in real x86 assembly", SCREEN_W / 2, 340, 30, ui::TEXT);
    ui::TextCentered("...running on a CPU we wrote in assembly", SCREEN_W / 2, 380, ui::FONT, ui::DIM);
    if (((int)(t * 2)) % 2 == 0) ui::TextCentered("Press ENTER to start", SCREEN_W / 2, 520, 30, ui::C_YELLOW);
    if (!a.fatal.empty()) {
        ui::TextCentered("STARTUP ERROR", SCREEN_W / 2, 620, 30, ui::C_RED);
        ui::TextCentered(a.fatal.c_str(), SCREEN_W / 2, 660, ui::FONT, ui::C_RED);
        return;
    }
    if (IsKeyPressed(KEY_ENTER) || IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        a.screen = Screen::LevelSelect;
        MaybeOpening(a);                    // 新存檔第一次開始：開場台詞
    }
}

// ============================================================================
//  側邊欄：選關畫面左上角的三條槓（或 Tab）打開，從左邊滑出來
//  要加新功能：寫一個 void MenuXxx(App&)，在 SIDE_ITEMS 加一行就好
// ============================================================================
struct SideItem { const char* label; const char* key; void (*run)(App&); };
static void MenuSkillTree(App& a) { OpenSkillTree(a, false); }
static void MenuTitle(App& a) { a.screen = Screen::Title; }
static void MenuSound(App& a) { FxToggleSound(a); }
static void MenuDaily(App& a) {
    int li = TodayDailyLevel(a);
    if (li >= 0) EnterLevel(a, li);
}
static void MenuCustom(App& a) { a.showCustom = true; }
static void MenuLanguage(App& a) { if (ui::ZhAvailable()) ui::SetZh(!ui::ZhOn(), !a.noSave); }
static const SideItem SIDE_ITEMS[] = {
    { "Daily Challenge", "", MenuDaily },
    { "Custom Levels", "",   MenuCustom },
    { "Skill Tree",   "F2",  MenuSkillTree },
    { "Sound",        "F3",  MenuSound },
    { "Language", "", MenuLanguage },
    { "Title Screen", "",    MenuTitle },
};
constexpr float SIDE_W = 320;
constexpr Rectangle HAMBURGER = { 20, 20, 48, 42 };

static void CloseSideMenu(App& a) { a.sideMenu = false; }

// 三條槓按鈕；按下去回傳 true
static bool Hamburger(bool open) {
    bool hover = ui::Hover(HAMBURGER);
    Color c = hover || open ? ui::ACCENT : ui::TEXT;
    if (hover) DrawRectangleRec(HAMBURGER, ui::PANEL_HI);
    for (int i = 0; i < 3; i++)
        DrawRectangle((int)HAMBURGER.x + 10, (int)HAMBURGER.y + 10 + i * 10, 28, 4, c);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// 畫側邊欄並處理它的輸入；回傳 true = 側邊欄擋住了選關畫面的滑鼠
static bool DrawSideMenu(App& a) {
    // 動畫：往目標慢慢靠近，畫的位置用 ease-out（一開始快、最後慢下來）
    float target = a.sideMenu ? 1.0f : 0.0f, dt = GetFrameTime();
    float step = dt / 0.18f;                                    // 0.18 秒拉完
    a.sideMenuT = a.sideMenuT < target ? std::fmin(target, a.sideMenuT + step) : std::fmax(target, a.sideMenuT - step);
    float t = a.sideMenuT, e = 1 - (1 - t) * (1 - t) * (1 - t);
    if (t > 0) {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.5f * e));
        float x = -SIDE_W * (1 - e);
        DrawRectangle((int)x, 0, (int)SIDE_W, SCREEN_H, ui::PANEL);
        DrawRectangle((int)(x + SIDE_W) - 2, 0, 2, SCREEN_H, ui::ACCENT);
        DrawText("MENU", (int)x + 84, 30, 30, ui::ACCENT);
        float y = 96;
        for (const auto& it : SIDE_ITEMS) {
            Rectangle r = { x + 16, y, SIDE_W - 32, 50 };
            bool hover = a.sideMenu && ui::Hover(r);
            DrawRectangleRec(r, hover ? ui::PANEL_HI : ui::BG);
            DrawRectangleLinesEx(r, 2, hover ? ui::ACCENT : ui::BORDER);
            std::string label = it.label;
            if (it.run == MenuSound) label = FxSoundOn() ? "Sound: on" : "Sound: off";
            if (it.run == MenuLanguage) label = !ui::ZhAvailable() ? "Language: English only" : ui::ZhOn() ? "Language: Chinese" : "Language: English";
            DrawText(label.c_str(), (int)r.x + 16, (int)r.y + 15, ui::FONT, ui::TEXT);
            if (it.key[0]) DrawText(it.key, (int)(r.x + r.width - 16 - MeasureText(it.key, ui::FONT)), (int)r.y + 15, ui::FONT, ui::DIM);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                CloseSideMenu(a);
                a.sideMenuT = 0;                                // 換畫面了，回來時是收起來的
                it.run(a);
                return true;
            }
            y += 60;
        }
        int today = TodayDate(), li = a.progress.dailyDate == today ? a.set.Find(a.progress.dailyId) : -1;
        std::string d = li >= 0 ? "Today: " + a.set.levels[li].code + " " + a.set.levels[li].title : "Daily: 3 stars on a level you cleared";
        DrawText(d.c_str(), (int)x + 32, (int)y + 10, 16, ui::DIM);
        std::string st = "Streak: " + std::to_string(DailyStreak(a.progress, today)) + " day(s)" + (a.progress.daily.count(today) ? "  - done today" : "");
        DrawText(st.c_str(), (int)x + 32, (int)y + 32, 16, ui::C_YELLOW);
    }
    if (Hamburger(a.sideMenu)) { a.sideMenu = !a.sideMenu; return true; }
    if (!a.sideMenu) return t > 0;
    // 點側邊欄外面、Esc、Tab：收起來
    if ((IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && GetMouseX() > SIDE_W) ||
        IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_TAB)) CloseSideMenu(a);
    return true;
}

// 自訂關卡清單（側邊欄 Custom Levels）：levels/custom/ 的關卡，點一下進去玩
static void DrawCustomList(App& a) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.6f));
    Rectangle box = { SCREEN_W / 2.0f - 380, 90, 760, 620 };
    ui::Panel(box, nullptr);
    DrawRectangleLinesEx(box, 3, ui::ACCENT);
    DrawText("CUSTOM LEVELS", (int)box.x + 28, (int)box.y + 22, 30, ui::ACCENT);
    DrawText("levels/custom/*.txt  -  every instruction is unlocked", (int)box.x + 28, (int)box.y + 62, ui::FONT, ui::DIM);
    float y = box.y + 100;
    int shown = 0;
    for (int i = 0; i < (int)a.set.levels.size(); i++) {
        const LevelInfo& lv = a.set.levels[i];
        if (!lv.custom) continue;
        if (++shown > 9) break;
        Rectangle r = { box.x + 24, y, box.width - 48, 46 };
        Rectangle edit = { r.x + r.width - 190, r.y + 8, 80, 30 };
        bool hover = ui::Hover(r) && !ui::Hover(edit);
        DrawRectangleRec(r, hover ? ui::PANEL_HI : ui::BG);
        DrawRectangleLinesEx(r, 2, hover ? ui::ACCENT : ui::BORDER);
        std::string t = lv.code + "  " + ui::Tr(lv.title);
        DrawText(t.c_str(), (int)r.x + 14, (int)r.y + 13, ui::FONT, ui::TEXT);
        for (int k = 0; k < 3; k++) ui::Star({ r.x + r.width - 90 + k * 28, r.y + 23 }, 11, k < a.progress.Stars(lv.id));
        if (ui::Button(edit, "Edit")) { OpenLevelEditor(a, i); return; }
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { a.showCustom = false; EnterLevel(a, i); return; }
        y += 54;
    }
    if (shown == 0) {
        DrawText("No custom levels yet.", (int)box.x + 28, (int)y, ui::FONT, ui::TEXT);
        DrawText("Copy a level file into levels/custom/ (see levels/custom/README.md).", (int)box.x + 28, (int)y + 30, ui::FONT, ui::DIM);
        y += 70;
    }
    for (auto& e : a.set.customErrors) {
        for (auto& l : ui::WrapText(e, (int)box.width - 56, 16)) { DrawText(l.c_str(), (int)box.x + 28, (int)y, 16, ui::C_RED); y += 20; }
    }
    if (ui::Button({ box.x + box.width - 204, box.y + 22, 180, 40 }, "New Level")) { OpenLevelEditor(a, -1); return; }
    ui::TextCentered("Esc: back", (int)(box.x + box.width / 2), (int)(box.y + box.height) - 36, ui::FONT, ui::DIM);
    if (IsKeyPressed(KEY_ESCAPE) || (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !ui::Hover(box))) a.showCustom = false;
}

static void DrawLevelSelect(App& a) {
    if (a.showSkills) { DrawSkillTree(a); return; }
    if (a.showCustom) {
        ui::TextCentered("WORLD MAP", SCREEN_W / 2, 22, 40, ui::ACCENT);
        DrawWorldMap(a, true);
        DrawCustomList(a);
        return;
    }
    bool menuBlocks = a.sideMenu || a.sideMenuT > 0;           // 側邊欄開著：關卡卡片不接受點擊
    ui::TextCentered("WORLD MAP", SCREEN_W / 2, 22, 40, ui::ACCENT);
    DrawWorldMap(a, menuBlocks);
    if (a.screen != Screen::LevelSelect) return;               // 進關卡了
    char total[64];
    std::snprintf(total, sizeof total, "Total stars: %d / %d", TotalStars(a.progress, a.set), a.set.StoryCount() * 3);
    DrawText(total, SCREEN_W - 20 - MeasureText(total, ui::FONT), 34, ui::FONT, ui::C_YELLOW);
    if (!a.progressNote.empty()) ui::TextCentered(a.progressNote.c_str(), SCREEN_W / 2, 58, 10, ui::C_GREEN);
    {   // 每日挑戰（左上角三條槓旁邊）
        int li = TodayDailyLevel(a), today = TodayDate();
        if (li >= 0) {
            std::string d = "Daily: " + a.set.levels[li].code + " " + a.set.levels[li].title + (a.progress.daily.count(today) ? "  done" : "  (3 stars)");
            DrawText(d.c_str(), 84, 24, 16, a.progress.daily.count(today) ? ui::C_GREEN : ui::C_YELLOW);
            std::string st = "Streak " + std::to_string(DailyStreak(a.progress, today));
            DrawText(st.c_str(), 84, 44, 16, ui::DIM);
        }
    }
    ui::TextCentered("Arrows/WASD: walk   Click: go   Enter: play   I: intro   M: zoom   Tab: menu   F2: skills   Esc: title", SCREEN_W / 2, 770, ui::FONT, ui::DIM);
    bool wasOpen = a.sideMenu;
    DrawSideMenu(a);                                            // 最後畫：蓋在卡片上面
    if (wasOpen || a.screen != Screen::LevelSelect || a.showSkills) return;   // 側邊欄自己處理了按鍵
    if (IsKeyPressed(KEY_TAB)) { a.sideMenu = true; return; }
    if (IsKeyPressed(KEY_F2)) { OpenSkillTree(a, false); return; }
    if (IsKeyPressed(KEY_F12)) a.progress.unlockAll = !a.progress.unlockAll;
    if (IsKeyPressed(KEY_ESCAPE)) a.screen = Screen::Title;
}

static void DrawEnding(App& a) {
    ui::TextCentered("ALL SYSTEMS ONLINE", SCREEN_W / 2, 240, 60, ui::C_GREEN);
    ui::TextCentered("You programmed CodeBot through every level.", SCREEN_W / 2, 340, 30, ui::TEXT);
    char total[64];
    std::snprintf(total, sizeof total, "Total stars: %d / %d", TotalStars(a.progress, a.set), a.set.StoryCount() * 3);
    ui::TextCentered(total, SCREEN_W / 2, 420, 40, ui::C_YELLOW);
    ui::TextCentered("Press ENTER", SCREEN_W / 2, 560, ui::FONT, ui::DIM);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) a.screen = Screen::LevelSelect;
}

// ============================================================================
//  截圖模式（開發／寫報告用）
//    AwaySoMuch.exe --shot out.png title          標題畫面
//    AwaySoMuch.exe --shot out.png select         選關畫面（select:menu = 拉出側邊欄、select:custom = 自訂關卡清單）
//    AwaySoMuch.exe --shot out.png editor         關卡編輯器（新關卡；editor:C1 = 編輯那一關自訂關卡）
//    AwaySoMuch.exe --shot out.png M3             M3（或 main/follow-wall、舊編號 3），載入 solutions/main/follow-wall.asm
//    AwaySoMuch.exe --shot out.png 3:20           同上，先執行 20 步
//    AwaySoMuch.exe --shot out.png 3:end          同上，一路執行到結束（會出現結算視窗）
//    AwaySoMuch.exe --shot out.png 0:hints        第 0 關（教學），打開提示書並翻開全部提示
//    AwaySoMuch.exe --shot out.png 5:intro        第 5 關的關卡簡報（5:intro:3 = 選第 4 個新指令）
//    AwaySoMuch.exe --shot out.png skills         技能樹（照目前進度；skills:all = 假裝全部破完）
//    AwaySoMuch.exe --shot out.png 5:skills       從第 5 關打開技能樹（5:skills:detail = 打開選中指令的說明）
//    AwaySoMuch.exe --shot out.png 5:docs:ax      第 5 關按 Ctrl+F2 查 ax（指令會打開說明；暫存器、旗標、語法、格子會切到那個分頁）
//    AwaySoMuch.exe --shot out.png series:dev     dev 的系列標題過場（標題打完的樣子）
//    AwaySoMuch.exe --shot out.png ending:dev     dev 的破關台詞（不管有沒有破完）
//    AwaySoMuch.exe --shot out.png opening        開場台詞
//    AwaySoMuch.exe --shot out.png D1 --zoom 2    D1 以機器人為中心放大 2 倍（可以跟 N:步數 一起用：D1:30 --zoom 2）
//    AwaySoMuch.exe --shot out.png 1 --type "call Forward\n"
//                                              從預設程式開始，模擬在編輯器打字（\n = Enter、\b = Backspace）
//    AwaySoMuch.exe --shot out.png D1:end --fx 0.3
//                                              過關 / 出錯演出停在第 0.3 秒；D1:5 --fx 0.1 = 第 5 步的補間播到 0.1 秒
//  畫幾幀之後把畫面存成 PNG 就結束程式。截圖模式不會寫入任何存檔。
// ============================================================================
struct ShotMode {
    bool on = false;
    std::string out, what, type;
    float zoom = 0;                     // --zoom：地圖面板以機器人為中心放大（0 = 不放大）
    float fx = -1;                      // --fx：演出停在第幾秒（-1 = 直接畫播完的樣子）
    int frame = 0;
};

// 命令列裡的 \n \b \t 換成真的字元
static std::string Unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char c = s[++i];
            out += c == 'n' ? '\n' : c == 'b' ? '\b' : c == 't' ? '\t' : c;
        } else out += s[i];
    }
    return out;
}

static void SetupShot(App& a, const ShotMode& s) {
    a.noSave = true;
    a.fxFreeze = s.fx;
    a.progress.unlockAll = true;
    if (s.what == "title") return;
    if (OpenCutsceneShot(a, s.what)) return;   // opening、series:<id>、ending:<id>（蓋在標題畫面上）
    a.screen = Screen::LevelSelect;
    if (s.what == "select" || s.what == "map") { a.progress.unlockAll = false; return; }   // 照目前進度
    if (s.what == "map:new") { a.progress = Progress{}; return; }                       // 新存檔
    if (s.what == "map:all" || s.what == "map:zoom") {                                  // 假裝全部破完（map:zoom = 縮小看全圖）
        a.progress.unlockAll = false;
        for (auto& lv : a.set.levels) a.progress.rec[lv.id] = { 3, 1, 1 };
        a.view.zoom = s.what == "map:zoom";
        return;
    }
    if (s.what.rfind("map:", 0) == 0) {                                                 // map:D2 = CodeBot 站在 D2，照目前進度
        a.progress.unlockAll = false;
        int lv = a.set.Find(s.what.substr(4));
        if (lv >= 0) MapOnEnterLevel(a, lv);
        return;
    }
    if (s.what == "select:menu") { a.sideMenu = true; a.sideMenuT = 1; return; }
    if (s.what == "select:custom") { a.showCustom = true; return; }
    if (s.what.rfind("editor", 0) == 0) {   // editor = 新關卡；editor:C1 = 編輯那一關
        std::string arg = s.what.size() > 7 ? s.what.substr(7) : "";
        bool resave = arg.size() > 5 && arg.compare(arg.size() - 5, 5, ":save") == 0;   // editor:C1:save = 另存一份（測來回）
        if (resave) arg.resize(arg.size() - 5);
        OpenLevelEditor(a, arg.empty() ? -1 : a.set.Find(arg));
        if (resave) { a.edit.path.clear(); SaveLevelEditor(a); }
        return;
    }
    if (s.what.rfind("skills", 0) == 0) {   // skills = 照目前進度；skills:all = 假裝全部破完
        a.progress.unlockAll = false;       // 照真的進度顯示哪些「下一步可以學」
        if (s.what == "skills:all") for (auto& lv : a.set.levels) a.progress.rec[lv.id].stars = 3;
        OpenSkillTree(a, false);
        return;
    }
    // 關卡：dev/adder、D2 或舊的編號 0–15（例如 6 → dev/adder）
    size_t colon = s.what.find(':');
    std::string key = s.what.substr(0, colon);
    int level = a.set.Find(key);
    int n;
    if (level < 0 && ParseNumber(key, n)) level = a.set.Find(OldLevelId(n));
    if (level < 0) { std::printf("--shot: unknown level '%s'\n", key.c_str()); return; }
    EnterLevel(a, level);
    a.showBrief = false;                    // 其他截圖不要被簡報蓋住；要看簡報用 N:intro
    a.cut.open = false;                     // 也不要被系列過場蓋住；要看過場用 series:<id>
    a.variant = 0;                          // 變體地圖：截圖固定用第一張
    if (!s.type.empty()) {
        SetProgramText(a, DefaultProgramText());
        a.progSource = "(new program)";
        EditorTypeScript(a, Unescape(s.type));
    } else {
        LoadProgramFile(a, SolutionPath(a.set.levels[level]), false);
    }
    if (colon == std::string::npos) return;
    std::string steps = s.what.substr(colon + 1);
    if (steps.rfind("intro", 0) == 0) {     // intro 或 intro:N
        OpenBriefing(a);
        if (steps.size() > 6) a.briefSel = std::atoi(steps.c_str() + 6);
        return;
    }
    if (steps.rfind("docs:", 0) == 0) {     // docs:<字> = 在程式區對這個字按 Ctrl+F2（docs:ax、docs:loop、docs:Wall）
        OpenSkillTreeAt(a, steps.substr(5));
        return;
    }
    if (steps.rfind("skills", 0) == 0) {    // skills 或 skills:detail（打開選中指令的說明）
        OpenSkillTree(a, true);
        a.skillDetail = steps == "skills:detail";
        return;
    }
    if (steps == "hints") {                 // 打開提示書，全部提示都翻開
        OpenHints(a);
        a.hintsShown = (int)a.set.levels[a.cur].hints.size();
        return;
    }
    int stepCount = steps == "end" ? 1000000 : std::atoi(steps.c_str());
    for (int i = 0; i < stepCount && g_state.status <= ST_RUNNING; i++) StepOnce(a);
}

// 在 EndDrawing() 之前呼叫：先把 raylib 累積的繪圖指令送出，再讀回畫面
static void SaveShot(const ShotMode& s) {
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    ExportImage(img, s.out.c_str());
    UnloadImage(img);
}

// ---------------------------------------------------------------- 視窗縮放
//  遊戲一律畫在 SCREEN_W x SCREEN_H 的畫布上。視窗剛好是這個大小就直接畫（跟以前一模一樣）；
//  視窗被拉大拉小或全螢幕時，先畫到 RenderTexture，再等比例縮放到視窗中間（多出來的補黑邊）。
//  滑鼠用 SetMouseOffset / SetMouseScale 換算回畫布座標，所以各畫面的按鈕、拖曳都不用改。
struct WindowScaler {
    RenderTexture2D canvas{};
    int filter = -1;
    bool scaled = false;
    float scale = 1, ox = 0, oy = 0;

    // 每一幀開頭（處理輸入之前）呼叫
    void Update() {
        int ww = GetScreenWidth(), wh = GetScreenHeight();
        scaled = ww != SCREEN_W || wh != SCREEN_H;
        if (!scaled) { scale = 1; ox = oy = 0; SetMouseOffset(0, 0); SetMouseScale(1, 1); return; }
        scale = std::min(ww / (float)SCREEN_W, wh / (float)SCREEN_H);
        ox = std::floor((ww - SCREEN_W * scale) / 2);
        oy = std::floor((wh - SCREEN_H * scale) / 2);
        SetMouseOffset(-(int)ox, -(int)oy);
        SetMouseScale(1 / scale, 1 / scale);
        if (canvas.id == 0) canvas = LoadRenderTexture(SCREEN_W, SCREEN_H);
        // 整數倍放大用最近鄰（像素圖不糊）；其他倍率用雙線性（不會一格粗一格細）
        int want = std::fabs(scale - std::round(scale)) < 0.001f ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR;
        if (want != filter) { SetTextureFilter(canvas.texture, want); filter = want; }
    }
    void Begin() {
        if (scaled) BeginTextureMode(canvas);
        else BeginDrawing();
    }
    // 畫完畫布：縮放時把畫布貼到視窗上。之後還要 EndDrawing()（中間可以截圖）
    void Present() {
        if (!scaled) return;
        EndTextureMode();
        BeginDrawing();
        ClearBackground(BLACK);
        Rectangle src = { 0, 0, (float)SCREEN_W, -(float)SCREEN_H };    // RenderTexture 上下顛倒
        DrawTexturePro(canvas.texture, src, { ox, oy, SCREEN_W * scale, SCREEN_H * scale }, { 0, 0 }, 0, WHITE);
    }
};

// ============================================================================
//  main
// ============================================================================
int main(int argc, char** argv) {
    ShotMode shot;
    if (argc >= 4 && std::string(argv[1]) == "--shot") {
        shot.on = true;
        shot.out = std::filesystem::absolute(argv[2]).string();   // 先轉絕對路徑，下一行會換目錄
        shot.what = argv[3];
        for (int k = 4; k + 1 < argc; k += 2) {
            std::string opt = argv[k];
            if (opt == "--type") shot.type = argv[k + 1];
            else if (opt == "--zoom") shot.zoom = (float)std::atof(argv[k + 1]);
            else if (opt == "--fx") shot.fx = (float)std::atof(argv[k + 1]);
        }
    }
    ChangeToProjectRoot();
    App a;

    char msg[256];
    if (!CheckCoreLayout(msg, sizeof msg)) a.fatal = msg;
    std::string err;
    if (a.fatal.empty() && !LoadAllLevels("levels", a.set, err)) a.fatal = err;
    if (a.fatal.empty()) {
        if (!LoadWorldMap("levels/map.txt", a.set, a.world, err)) a.fatal = err;
        else a.set.map = &a.world;
    }
    if (!LoadReference("levels/reference.txt", a.ref, err)) a.refError = err;
    if (!a.refError.empty()) a.treeError = a.refError;
    else if (!LoadSkillTree("levels/skilltree.txt", a.ref, a.tree, err)) a.treeError = err;
    if (a.fatal.empty()) LoadProgress(PROGRESS_PATH, a.set, a.progress, &a.progressNote, !shot.on);   // 截圖模式不寫檔

    SetTraceLogLevel(LOG_WARNING);          // 主控台只留警告，F11 的 CPU 狀態才看得清楚
    // 截圖模式加 --size 1600x1000：用這個視窗大小截圖（測縮放用），例如
    //    AwaySoMuch.exe --shot out.png M3:15 --size 1600x1000
    int winW = SCREEN_W, winH = SCREEN_H;
    for (int k = 4; shot.on && k + 1 < argc; k++)
        if (std::string(argv[k]) == "--size" && std::sscanf(argv[k + 1], "%dx%d", &winW, &winH) != 2) winW = SCREEN_W, winH = SCREEN_H;
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(winW, winH, "AwaySoMuch");
    SetWindowMinSize(SCREEN_W / 2, SCREEN_H / 2);
    WindowScaler view;
    SetExitKey(KEY_NULL);                   // Esc 用來回上一頁，關視窗用右上角
    SetTargetFPS(60);
    ui::InitLang();
    for (int k = 4; shot.on && k < argc; k++)               // --zh：截圖用中文介面（不寫設定）
        if (std::string(argv[k]) == "--zh") ui::SetZh(true, false);
    if (!shot.on) FxInitAudio();
    if (shot.on && a.fatal.empty()) {
        SetupShot(a, shot);
        if (shot.zoom > 0 && a.screen == Screen::Level) ZoomMapOnRobot(a, shot.zoom);
    }

    while (!WindowShouldClose()) {
        // Alt+Enter：全螢幕（無邊框視窗）/ 回到視窗。這一幀不處理其他輸入，Enter 才不會漏到畫面裡
        if (!shot.on && (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER)) {
            ToggleBorderlessWindowed();
            BeginDrawing(); ClearBackground(BLACK); EndDrawing();
            continue;
        }
        view.Update();
        FxUpdate(a);
        FxMusic(!shot.on && !a.cut.open && (a.screen == Screen::Level || a.screen == Screen::LevelSelect) &&
                a.cur >= 0 && a.cur < (int)a.set.levels.size() ? a.set.levels[a.cur].series : -1);
        if (!shot.on && IsKeyPressed(KEY_F3)) {
            FxToggleSound(a);
            if (a.screen == Screen::Level) SetMessage(a, FxSoundOn() ? "Sound on" : "Sound off");
        }
        if (!shot.on && a.screen == Screen::Level && IsKeyPressed(KEY_F7)) {
            a.ghostOn = !a.ghostOn;
            SetMessage(a, a.ghost.empty() ? "Ghost: clear the level once to record one" : a.ghostOn ? "Ghost on (your fastest clear)" : "Ghost off");
        }
        bool cutFrame = a.cut.open;         // 這一幀開頭過場還開著：整幀都交給過場（跳過的那個按鍵不會漏到底下）
        if (shot.on) {
            // 截圖模式不處理輸入
        } else if (cutFrame) {
            UpdateCutscene(a);
        } else if (a.screen == Screen::Level && a.showSkills) {
            // 技能樹開著：按鍵交給 DrawSkillTree
        } else if (a.screen == Screen::Level && a.showBrief && !a.showResult && IsKeyPressed(KEY_F1)) {
            a.showBrief = false;                // 簡報開著按 F1：關掉簡報，直接打開提示書
            OpenHints(a);
        } else if (a.screen == Screen::Level && (a.showHints || a.showBrief || a.tutorialStep >= 0) && !a.showResult) {
            // 提示書或關卡簡報開著：按鍵交給 DrawHintBook / DrawBriefing（Esc 關閉）
        } else if (a.screen == Screen::Level && !a.showResult) UpdateLevel(a);
        else if (a.screen == Screen::Level && !FxDone(a)) {
            // 過關 / 出錯演出還在播：按鍵或點一下就跳過，直接看結算視窗
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ESCAPE) || IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) FxSkip(a);
        }
        else if (a.screen == Screen::Level && IsKeyPressed(KEY_ESCAPE)) a.showResult = false;

        if (a.edit.testing && a.screen == Screen::LevelSelect) {   // 從編輯器進去試玩的關卡：離開就回編輯器
            a.edit.testing = false;
            a.showCustom = false;
            a.screen = Screen::Editor;
        }
        ApplyTheme(a);
        view.Begin();
        ClearBackground(ui::BG);
        if (cutFrame) DrawCutscene(a);
        else switch (a.screen) {
        case Screen::Title:       DrawTitle(a); break;
        case Screen::LevelSelect: DrawLevelSelect(a); break;
        case Screen::Level:       DrawLevel(a); break;
        case Screen::Ending:      DrawEnding(a); break;
        case Screen::Editor:      DrawLevelEditor(a); break;
        }
        view.Present();
        if (shot.on && ++shot.frame == 3) { SaveShot(shot); EndDrawing(); break; }
        EndDrawing();
    }
    SaveIfDirty(a);                         // 直接關視窗也不會弄丟剛打的程式
    FxCloseAudio();
    ui::CloseLang();
    CloseWindow();
    return 0;
}
