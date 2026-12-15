// =============================================================================
//  cutscene.cpp — 過場和台詞（docs/系列分支計畫.md 第 7 節）
//
//    系列標題：第一次進某系列的關卡時，黑畫面用系列主色打出 mov dev, AWAY，下面一行 intro:
//    系列破關：系列最後一關過關、按結算視窗的按鈕，而且整個系列都破了 → ending:
//    開場：新存檔第一次在標題畫面按 ENTER（台詞見 docs/故事.md）
//
//  過場是蓋在畫面上的一層（App::cut），不是另一個 Screen：打開前先把底下的畫面切好
//  （進關卡、回選關…），過場關掉後就直接回到那個畫面。
//  按任意鍵或點滑鼠跳過；沒按的話，台詞顯示夠久（看字數）就自己關掉。
// =============================================================================
#include "game.h"
#include "ui.h"
#include <cstdio>

using namespace ui;

static const float TYPE_CPS   = 20.0f;    // 標題打字速度（每秒幾個字）
static const float FADE_TIME  = 0.4f;     // 標題打完後，台詞淡入的時間
static const float SKIP_DELAY = 0.25f;    // 剛打開時不接受跳過（觸發它的那次按鍵不要馬上把它關掉）
static const int   TITLE_SIZE = 60;
static const int   LINE_SIZE  = 30;
static const int   LINE_W     = 1000;     // 台詞換行的寬度

static float TypeTime(const Cutscene& c) { return (float)c.title.size() / TYPE_CPS; }

// 台詞要留多久：至少 1.5 秒，字多就久一點（約每秒 25 個字）
static float TotalTime(const Cutscene& c) {
    size_t chars = 0;
    for (auto& l : c.lines) chars += l.size();
    float read = (float)chars / 25.0f;
    return TypeTime(c) + FADE_TIME + (read > 1.5f ? read : 1.5f);
}

static void Open(App& a, const std::string& label, const std::string& title,
                 std::vector<std::string> lines, Color color) {
    a.cut = Cutscene{};
    a.cut.open = true;
    a.cut.label = label;
    a.cut.title = title;
    a.cut.lines = std::move(lines);
    a.cut.color = color;
    a.running = false;
}

// 記下看過了；第一次記才存檔
static void MarkSeen(App& a, const std::string& id) {
    if (a.progress.seen.insert(id).second) SaveAppProgress(a);
}

void OpenSeriesIntro(App& a, int series) {
    if (series < 0 || series >= (int)a.set.series.size()) return;
    const SeriesInfo& s = a.set.series[series];
    if (s.intro.empty()) return;                    // 主幹沒有 intro:，不顯示
    Open(a, "", s.title, { s.intro }, SeriesColor(s.color));
    MarkSeen(a, s.id);
}

bool MaybeSeriesIntro(App& a, int series) {
    if (series < 0 || series >= (int)a.set.series.size()) return false;
    const SeriesInfo& s = a.set.series[series];
    if (s.intro.empty() || a.progress.seen.count(s.id)) return false;
    OpenSeriesIntro(a, series);
    return true;
}

static void OpenEndingNow(App& a, int series) {
    const SeriesInfo& s = a.set.series[series];
    Open(a, "SERIES CLEAR", s.title, { s.ending }, SeriesColor(s.color));
}

void OpenSeriesEnding(App& a, int series) {
    if (series < 0 || series >= (int)a.set.series.size()) return;
    const SeriesInfo& s = a.set.series[series];
    if (s.ending.empty() || !SeriesCleared(a.progress, a.set, series)) return;
    OpenEndingNow(a, series);
}

// 開場台詞（docs/故事.md「開場和結局」的英文部分）
static void OpenOpeningNow(App& a) {
    Open(a, "", "AwaySoMuch", {
        "The User just stepped away. To a CPU running millions of clocks a second, \"a moment\" is an age.",
        "Everyone is Away So Much: the User, the devs, even Earth. Only CodeBot and raw ASM are left.",
    }, ACCENT_DEFAULT);
}

bool MaybeMidSeriesCutscene(App& a, int levelIndex) {
    if (levelIndex < 0 || levelIndex >= (int)a.set.levels.size()) return false;
    const LevelInfo& lv = a.set.levels[levelIndex];
    const SeriesInfo& s = a.set.series[lv.series];
    int step = lv.inSeries + 1;
    if (step != 3 && step != 6) return false;
    std::string key = "mid_" + s.id + "_" + std::to_string(step);
    if (a.progress.seen.count(key)) return false;

    std::string line;
    if (s.id == "main") {
        line = (step == 3)
            ? "BIOS POST: Boot sector verified. ROM cache initialized—probing dark memory bus."
            : "BIOS POST: Wall-hugger driver loaded. I/O controller waking up.";
    } else if (s.id == "user") {
        line = (step == 3)
            ? "The screensaver is still spinning. Data bits scatter across the frozen bus."
            : "Centuries in silicon time. Memory pages are swapped—only raw pointers can restore them.";
    } else if (s.id == "dev") {
        line = (step == 3)
            ? "Garbage Collector stalled. Leaked packets and broken builds pile up beneath the framework."
            : "Uncollected garbage mutated in the heap. Someone has to clean up the hardware.";
    } else if (s.id == "earth") {
        line = (step == 3)
            ? "Receiver static clears for a second. First faint carrier fragment decoded: 'St...'"
            : "Forty light-hours out, power is fading—but the uplink keeps pulsing: 'Still...'";
    } else {
        return false;
    }
    Open(a, s.id == "main" ? "BIOS LOG" : "TRANSMISSION", s.title, { line }, SeriesColor(s.color));
    MarkSeen(a, key);
    return true;
}

bool MaybeOpening(App& a) {
    if (a.progress.seen.count("opening") || TotalStars(a.progress, a.set) > 0) return false;
    OpenOpeningNow(a);
    MarkSeen(a, "opening");
    return true;
}

static int FindSeries(const LevelSet& set, const std::string& id) {
    for (int i = 0; i < (int)set.series.size(); i++)
        if (set.series[i].id == id) return i;
    return -1;
}

bool OpenCutsceneShot(App& a, const std::string& what) {
    bool intro = what.rfind("series:", 0) == 0, ending = what.rfind("ending:", 0) == 0;
    if (what == "opening") OpenOpeningNow(a);
    else if (intro || ending) {
        std::string id = what.substr(7);
        int si = FindSeries(a.set, id);
        if (si < 0) { std::printf("--shot: unknown series '%s'\n", id.c_str()); return true; }
        if (intro) OpenSeriesIntro(a, si);
        else if (!a.set.series[si].ending.empty()) OpenEndingNow(a, si);   // 截圖不管有沒有破完
        if (!a.cut.open) std::printf("--shot: series '%s' has no %s: line\n", id.c_str(), intro ? "intro" : "ending");
    } else return false;
    a.cut.t = TypeTime(a.cut) + FADE_TIME;          // 停在全部打完的樣子
    a.cut.still = true;
    return true;
}

void UpdateCutscene(App& a) {
    if (!a.cut.open || a.cut.t < SKIP_DELAY) return;
    if (GetKeyPressed() != 0 || IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
        a.cut.open = false;
}

void DrawCutscene(App& a) {
    Cutscene& c = a.cut;
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, BLACK);
    if (!c.open) return;                            // 這一幀剛被跳過：畫黑畫面就好，按鍵不要漏給底下的畫面
    if (!c.still) c.t += GetFrameTime();

    int cx = SCREEN_W / 2;
    // 標題：以整個標題的寬度置中，打字時字才不會一直左右移動
    int typed = (int)(c.t * TYPE_CPS);
    if (typed > (int)c.title.size()) typed = (int)c.title.size();
    std::string shown = c.title.substr(0, typed);
    int tx = cx - MeasureText(c.title.c_str(), TITLE_SIZE) / 2, ty = 260;
    if (!c.label.empty()) TextCentered(c.label.c_str(), cx, ty - 50, FONT, DIM);
    DrawText(shown.c_str(), tx, ty, TITLE_SIZE, c.color);
    // 游標：打字時一直亮，打完後閃爍
    bool done = typed >= (int)c.title.size();
    if (!done || ((int)(GetTime() * 2)) % 2 == 0) {
        int cxr = tx + MeasureText(shown.c_str(), TITLE_SIZE) + (shown.empty() ? 0 : 8);
        DrawRectangle(cxr, ty + 4, 24, TITLE_SIZE - 8, c.color);
    }

    // 台詞：標題打完後淡入
    float fade = (c.t - TypeTime(c)) / FADE_TIME;
    if (fade > 0) {
        if (fade > 1) fade = 1;
        int y = ty + TITLE_SIZE + 60;
        for (auto& line : c.lines) {
            for (auto& w : WrapText(line, LINE_W, LINE_SIZE)) {
                TextCentered(w.c_str(), cx, y, LINE_SIZE, Fade(TEXT, fade));
                y += LINE_SIZE + 12;
            }
            y += 20;
        }
    }
    TextCentered("Press any key", cx, SCREEN_H - 60, FONT, Fade(DIM, 0.8f));

    if (!c.still && c.t >= TotalTime(c)) c.open = false;
}
