// =============================================================================
//  main.cpp — CodeBot 主程式：視窗、主迴圈、畫面切換、執行控制
//
//  每一幀：處理輸入 →（Run 中）呼叫組語的 Core_Step → 讀 g_state 把畫面畫出來。
//  C++ 這邊不做任何遊戲規則判定，規則全部在 asm/ 裡。
//
//  快捷鍵：F5 Run/Pause  F10 Step  F9 Step Back  F4 Reset  F1 Hint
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

static const char* PROGRESS_PATH = "saves/progress.txt";
static const int   SPEEDS[4] = { 4, 8, 16, 32 };      // 每秒幾步
static const size_t HISTORY_MAX = 20000;

// ============================================================================
//  執行控制
// ============================================================================
void SetMessage(App& a, const std::string& msg, bool error) {
    a.message = msg;
    a.messageError = error;
}

// 讓地圖顯示關卡初始狀態（程式有錯時也要看得到地圖）
static void ResetWorldOnly(App& a) {
    g_level = a.levels[a.cur].def;
    g_ninstr = g_nvars = g_ninit = g_nlabels = 0;
    Core_Assemble();
    Core_Reset();
}

// 編輯器改了程式：停止執行、地圖回到初始狀態（等按 Run / Step 再組譯）
void ProgramChanged(App& a) {
    a.prepared = false;
    a.running = false;
    a.history.clear();
    a.showResult = false;
    ResetWorldOnly(a);
    SetMessage(a, "F5 Run   F10 Step   (auto-saves when you stop typing)");
}

bool PrepareProgram(App& a) {
    a.prepared = false;
    a.running = false;
    a.history.clear();
    a.showResult = false;
    const LevelInfo& lv = a.levels[a.cur];
    g_level = lv.def;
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

static void OnFinished(App& a) {
    a.running = false;
    a.showResult = true;
    if (g_state.status == ST_WON) {
        RecordWin(a.progress, a.cur, g_state.stars, g_blockCount, (int)g_state.clocks);
        if (!a.noSave) {
            std::filesystem::create_directories("saves");
            SaveProgress(PROGRESS_PATH, a.progress);
        }
        SetMessage(a, "Level clear!");
    } else {
        SetMessage(a, std::string("CPU exception: ") + FaultName(g_state.fault), true);
    }
}

void StepOnce(App& a) {
    if (!a.prepared && !PrepareProgram(a)) return;
    if (g_state.status >= ST_WON) return;
    if (a.history.size() >= HISTORY_MAX) a.history.pop_front();   // deque：丟最舊的一步不用搬資料
    a.history.push_back(g_state);                    // Step Back = 把這份蓋回去
    int st = Core_Step();
    if (st >= ST_WON) OnFinished(a);
}

void StepBack(App& a) {
    if (a.history.empty()) return;
    g_state = a.history.back();
    a.history.pop_back();
    a.running = false;
    a.showResult = false;
    SetMessage(a, "Stepped back to clock " + std::to_string(g_state.clocks));
}

void ResetRun(App& a) {
    PrepareProgram(a);
    a.progScroll = 0;
}

// fallbackToDefault：進關卡時用（沒有存檔就給預設程式）；否則是 F6 / F8，可以 Ctrl+Z 回到原本的程式
static void LoadProgramFile(App& a, const std::string& path, bool fallbackToDefault) {
    std::string text;
    if (ReadTextFile(path, text)) a.progSource = path;
    else if (fallbackToDefault) { text = DefaultProgramText(); a.progSource = "(new program)"; }
    else { SetMessage(a, "No file " + path, true); return; }
    SetProgramText(a, text, !fallbackToDefault);
    PrepareProgram(a);
}

void EnterLevel(App& a, int index) {
    SaveIfDirty(a);                     // 先把上一關的程式存起來
    a.cur = index;
    a.screen = Screen::Level;
    a.hintsShown = 0;
    a.progScroll = 0;
    a.memScroll = 0;
    a.speed = 0;
    LoadProgramFile(a, SavePath(index + 1), true);
}

// ============================================================================
//  關卡畫面
// ============================================================================
static bool IsBreakpoint(const App& a, int ip) {
    return ip >= 0 && ip < (int)a.prog.code.size() && a.prog.code[ip].breakpoint;
}

static void UpdateLevel(App& a) {
    // ---- 快捷鍵 ----
    if (IsKeyPressed(KEY_ESCAPE)) { SaveIfDirty(a); a.screen = Screen::LevelSelect; a.running = false; return; }

    // ---- 程式區打字（沒有用字母當快捷鍵，所以編輯器一直有鍵盤焦點）----
    EditorKeyboard(a);
    EditorAutosave(a);

    if (IsKeyPressed(KEY_F5)) {
        if (a.running) a.running = false;
        else if (a.prepared || PrepareProgram(a)) { a.running = g_state.status <= ST_RUNNING; a.skipBreakpointOnce = true; }
    }
    if (IsKeyPressed(KEY_F10) || IsKeyPressedRepeat(KEY_F10)) { a.running = false; StepOnce(a); }
    if (IsKeyPressed(KEY_F9) || IsKeyPressedRepeat(KEY_F9)) StepBack(a);
    if (IsKeyPressed(KEY_F4)) ResetRun(a);
    if (IsKeyPressed(KEY_F6)) LoadProgramFile(a, a.progSource == "(new program)" ? SavePath(a.cur + 1) : a.progSource, false);
    if (IsKeyPressed(KEY_F8)) LoadProgramFile(a, SolutionPath(a.cur + 1), false);
    if (IsKeyPressed(KEY_F11)) { std::fflush(stdout); Core_DumpState(); }
    if (IsKeyPressed(KEY_F1)) {
        const auto& hints = a.levels[a.cur].hints;
        if (a.hintsShown < (int)hints.size()) a.hintsShown++;
        if (a.hintsShown > 0) SetMessage(a, "Hint: " + hints[a.hintsShown - 1]);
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
    const LevelInfo& lv = a.levels[a.cur];
    DrawRectangleRec(RECT_TOPBAR, ui::PANEL_HI);
    char title[128];
    std::snprintf(title, sizeof title, "LEVEL %d  %s", lv.number, lv.title.c_str());
    DrawText(title, 16, 12, ui::FONT, ui::ACCENT);
    int x = 32 + MeasureText(title, ui::FONT);
    std::string goal = lv.text;
    while (!goal.empty() && MeasureText(goal.c_str(), ui::FONT) > SCREEN_W - x - 20) goal.pop_back();
    DrawText(goal.c_str(), x, 12, ui::FONT, ui::TEXT);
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
    if (btn("Hint", 70)) {
        const auto& hints = a.levels[a.cur].hints;
        if (a.hintsShown < (int)hints.size()) a.hintsShown++;
        if (a.hintsShown > 0) SetMessage(a, "Hint: " + hints[a.hintsShown - 1]);
    }
    if (btn("Menu", 70)) { SaveIfDirty(a); a.screen = Screen::LevelSelect; a.running = false; }

    // 訊息
    x += 8;
    std::string msg = a.message;
    while (!msg.empty() && MeasureText(msg.c_str(), ui::FONT) > r.x + r.width - x) msg.pop_back();
    DrawText(msg.c_str(), (int)x, (int)(y + 9), ui::FONT, a.messageError ? ui::C_RED : ui::DIM);
}

static void DrawResult(App& a) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.55f));
    Rectangle box = { SCREEN_W / 2.0f - 280, SCREEN_H / 2.0f - 170, 560, 300 };
    bool won = g_state.status == ST_WON;
    ui::Panel(box, nullptr);
    DrawRectangleLinesEx(box, 3, won ? ui::C_GREEN : ui::C_RED);
    int cx = (int)(box.x + box.width / 2);
    const LevelInfo& lv = a.levels[a.cur];
    if (won) {
        ui::TextCentered("LEVEL CLEAR", cx, (int)box.y + 24, 40, ui::C_GREEN);
        for (int i = 0; i < 3; i++)
            ui::Star({ (float)cx - 70 + i * 70, box.y + 110 }, 26, i < g_state.stars);
        char line[128];
        std::snprintf(line, sizeof line, "Blocks  %d   (star at <= %d)", g_blockCount, lv.def.starBlocks);
        ui::TextCentered(line, cx, (int)box.y + 160, ui::FONT, ui::TEXT);
        std::snprintf(line, sizeof line, "Clocks  %u   (star at <= %d)", g_state.clocks, lv.def.starClocks);
        ui::TextCentered(line, cx, (int)box.y + 188, ui::FONT, ui::TEXT);
        bool last = a.cur + 1 >= LEVEL_COUNT;
        if (ui::Button({ box.x + 60, box.y + 236, 200, 44 }, last ? "Finish" : "Next Level") || IsKeyPressed(KEY_ENTER)) {
            if (last) a.screen = Screen::Ending;
            else EnterLevel(a, a.cur + 1);
        }
        if (ui::Button({ box.x + 300, box.y + 236, 200, 44 }, "Stay")) a.showResult = false;
    } else {
        ui::TextCentered("CPU EXCEPTION", cx, (int)box.y + 24, 40, ui::C_RED);
        ui::TextCentered(FaultName(g_state.fault), cx, (int)box.y + 84, 30, ui::C_YELLOW);
        int ip = g_state.curIP;
        std::string at = ip < (int)a.prog.code.size()
            ? "at block " + std::to_string(ip + 1) + ":  " + a.prog.code[ip].text
            : "at the end of the program";
        ui::TextCentered(at.c_str(), cx, (int)box.y + 136, ui::FONT, ui::TEXT);
        char line[64];
        std::snprintf(line, sizeof line, "clock %u", g_state.clocks);
        ui::TextCentered(line, cx, (int)box.y + 166, ui::FONT, ui::DIM);
        if (ui::Button({ box.x + 30, box.y + 236, 160, 44 }, "Step Back")) StepBack(a);
        if (ui::Button({ box.x + 200, box.y + 236, 160, 44 }, "Reset")) ResetRun(a);
        if (ui::Button({ box.x + 370, box.y + 236, 160, 44 }, "Close")) a.showResult = false;
    }
}

static void DrawLevel(App& a) {
    DrawTopBar(a);
    DrawMapPanel(a, RECT_MAP);
    ProgramPanel(a, RECT_PROGRAM);
    DrawRegisterPanel(a, RECT_REGS);
    DrawMemoryPanel(a, RECT_MEMORY);
    DrawControls(a);
    if (a.showResult) DrawResult(a);
}

// ============================================================================
//  標題、選關、結局
// ============================================================================
static void DrawTitle(App& a) {
    double t = GetTime();
    // 背景：電路板線條
    for (int y = 0; y < SCREEN_H; y += 40) DrawLine(0, y, SCREEN_W, y, ui::PCB);
    for (int x = 0; x < SCREEN_W; x += 40) DrawLine(x, 0, x, SCREEN_H, ui::PCB);
    ui::TextCentered("CodeBot", SCREEN_W / 2, 220, 100, ui::ACCENT);
    ui::TextCentered("Program a robot in real x86 assembly", SCREEN_W / 2, 340, 30, ui::TEXT);
    ui::TextCentered("...running on a CPU we wrote in assembly", SCREEN_W / 2, 380, ui::FONT, ui::DIM);
    if (((int)(t * 2)) % 2 == 0) ui::TextCentered("Press ENTER to start", SCREEN_W / 2, 520, 30, ui::C_YELLOW);
    if (!a.fatal.empty()) {
        ui::TextCentered("STARTUP ERROR", SCREEN_W / 2, 620, 30, ui::C_RED);
        ui::TextCentered(a.fatal.c_str(), SCREEN_W / 2, 660, ui::FONT, ui::C_RED);
        return;
    }
    if (IsKeyPressed(KEY_ENTER) || IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) a.screen = Screen::LevelSelect;
}

static void DrawLevelSelect(App& a) {
    ui::TextCentered("SELECT LEVEL", SCREEN_W / 2, 60, 40, ui::ACCENT);
    for (int i = 0; i < LEVEL_COUNT && i < (int)a.levels.size(); i++) {
        float w = 210, h = 180;
        float x = 85 + (i % 5) * (w + 24), y = 160 + (i / 5) * (h + 40);
        Rectangle r = { x, y, w, h };
        bool open = IsUnlocked(a.progress, i);
        bool hover = open && ui::Hover(r);
        DrawRectangleRec(r, hover ? ui::PANEL_HI : ui::PANEL);
        DrawRectangleLinesEx(r, 2, hover ? ui::ACCENT : ui::BORDER);
        char num[8];
        std::snprintf(num, sizeof num, "%d", i + 1);
        ui::TextCentered(num, (int)(x + w / 2), (int)y + 20, 60, open ? ui::TEXT : ui::DIM);
        ui::TextCentered(a.levels[i].title.c_str(), (int)(x + w / 2), (int)y + 96, ui::FONT, open ? ui::TEXT : ui::DIM);
        if (open) {
            for (int s = 0; s < 3; s++)
                ui::Star({ x + w / 2 - 36 + s * 36, y + 146 }, 14, s < a.progress.rec[i].stars);
        } else {
            ui::TextCentered("LOCKED", (int)(x + w / 2), (int)y + 136, ui::FONT, ui::DIM);
        }
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) EnterLevel(a, i);
    }
    char total[64];
    std::snprintf(total, sizeof total, "Total stars: %d / %d", TotalStars(a.progress), LEVEL_COUNT * 3);
    ui::TextCentered(total, SCREEN_W / 2, 640, 30, ui::C_YELLOW);
    ui::TextCentered("Esc: title    F12: unlock all levels (dev)", SCREEN_W / 2, 700, ui::FONT, ui::DIM);
    if (IsKeyPressed(KEY_F12)) a.progress.unlockAll = !a.progress.unlockAll;
    if (IsKeyPressed(KEY_ESCAPE)) a.screen = Screen::Title;
}

static void DrawEnding(App& a) {
    ui::TextCentered("ALL SYSTEMS ONLINE", SCREEN_W / 2, 240, 60, ui::C_GREEN);
    ui::TextCentered("You programmed CodeBot through all 10 levels.", SCREEN_W / 2, 340, 30, ui::TEXT);
    char total[64];
    std::snprintf(total, sizeof total, "Total stars: %d / %d", TotalStars(a.progress), LEVEL_COUNT * 3);
    ui::TextCentered(total, SCREEN_W / 2, 420, 40, ui::C_YELLOW);
    ui::TextCentered("Press ENTER", SCREEN_W / 2, 560, ui::FONT, ui::DIM);
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) a.screen = Screen::LevelSelect;
}

// ============================================================================
//  截圖模式（開發／寫報告用）
//    CodeBot.exe --shot out.png title          標題畫面
//    CodeBot.exe --shot out.png select         選關畫面
//    CodeBot.exe --shot out.png 3              第 3 關，載入 solutions/level03.asm
//    CodeBot.exe --shot out.png 3:20           同上，先執行 20 步
//    CodeBot.exe --shot out.png 3:end          同上，一路執行到結束（會出現結算視窗）
//    CodeBot.exe --shot out.png 1 --type "call Forward\n"
//                                              從預設程式開始，模擬在編輯器打字（\n = Enter、\b = Backspace）
//  畫幾幀之後把畫面存成 PNG 就結束程式。截圖模式不會寫入任何存檔。
// ============================================================================
struct ShotMode {
    bool on = false;
    std::string out, what, type;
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
    a.progress.unlockAll = true;
    if (s.what == "title") return;
    a.screen = Screen::LevelSelect;
    if (s.what == "select") return;
    int level = std::atoi(s.what.c_str());
    if (level < 1 || level > (int)a.levels.size()) return;
    EnterLevel(a, level - 1);
    if (!s.type.empty()) {
        SetProgramText(a, DefaultProgramText());
        a.progSource = "(new program)";
        EditorTypeScript(a, Unescape(s.type));
    } else {
        LoadProgramFile(a, SolutionPath(level), false);
    }
    size_t colon = s.what.find(':');
    if (colon == std::string::npos) return;
    std::string steps = s.what.substr(colon + 1);
    int n = steps == "end" ? 1000000 : std::atoi(steps.c_str());
    for (int i = 0; i < n && g_state.status <= ST_RUNNING; i++) StepOnce(a);
}

// 在 EndDrawing() 之前呼叫：先把 raylib 累積的繪圖指令送出，再讀回畫面
static void SaveShot(const ShotMode& s) {
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    ExportImage(img, s.out.c_str());
    UnloadImage(img);
}

// ============================================================================
//  main
// ============================================================================
int main(int argc, char** argv) {
    ShotMode shot;
    if (argc >= 4 && std::string(argv[1]) == "--shot") {
        shot.on = true;
        shot.out = std::filesystem::absolute(argv[2]).string();   // 先轉絕對路徑，下一行會換目錄
        shot.what = argv[3];
        if (argc >= 6 && std::string(argv[4]) == "--type") shot.type = argv[5];
    }
    ChangeToProjectRoot();
    App a;

    char msg[256];
    if (!CheckCoreLayout(msg, sizeof msg)) a.fatal = msg;
    std::string err;
    if (a.fatal.empty() && !LoadAllLevels("levels", a.levels, err)) a.fatal = err;
    LoadProgress(PROGRESS_PATH, a.progress);

    SetTraceLogLevel(LOG_WARNING);          // 主控台只留警告，F11 的 CPU 狀態才看得清楚
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "CodeBot");
    SetExitKey(KEY_NULL);                   // Esc 用來回上一頁，關視窗用右上角
    SetTargetFPS(60);
    if (shot.on && a.fatal.empty()) SetupShot(a, shot);

    while (!WindowShouldClose()) {
        if (shot.on) {
            // 截圖模式不處理輸入
        } else if (a.screen == Screen::Level && !a.showResult) UpdateLevel(a);
        else if (a.screen == Screen::Level && IsKeyPressed(KEY_ESCAPE)) a.showResult = false;

        BeginDrawing();
        ClearBackground(ui::BG);
        switch (a.screen) {
        case Screen::Title:       DrawTitle(a); break;
        case Screen::LevelSelect: DrawLevelSelect(a); break;
        case Screen::Level:       DrawLevel(a); break;
        case Screen::Ending:      DrawEnding(a); break;
        }
        if (shot.on && ++shot.frame == 3) { SaveShot(shot); EndDrawing(); break; }
        EndDrawing();
    }
    SaveIfDirty(a);                         // 直接關視窗也不會弄丟剛打的程式
    CloseWindow();
    return 0;
}
