// =============================================================================
//  effects.cpp — 補間移動、8-bit 音效、出錯和過關演出
//
//  只看每一步前後的 GameState，不改任何遊戲狀態：規則和時脈照舊由組語決定，
//  這裡只決定「畫在哪裡、發出什麼聲音」。
//    main.cpp   StepOnce → FxStep；停下來 → FxFinish；重來、倒退 → FxReset；每一幀 → FxUpdate
//    render.cpp 用 FxRobotPose / FxEnemyPos 畫機器人和病毒，用 a.fx.endT 畫演出
//
//  音效是啟動時用方波算出來的，不用帶音檔（也沒有授權問題）。F3 開關，記在 saves/settings.txt。
// =============================================================================
#include "game.h"
#include "ui.h"
#include "util.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>

static const char* SETTINGS_PATH = "saves/settings.txt";

// ---------------------------------------------------------------- 音效
struct Note { float freq, sec; };           // freq = 0 是休止
struct SfxDef { std::vector<Note> notes; float volume; };

static const SfxDef SFX[SFX_COUNT] = {
    /* STEP   */ { { { 180, 0.025f }, { 140, 0.025f } }, 0.22f },
    /* TURN   */ { { { 300, 0.02f }, { 360, 0.025f } }, 0.20f },
    /* PICK   */ { { { 660, 0.05f }, { 990, 0.08f } }, 0.40f },
    /* DROP   */ { { { 520, 0.05f }, { 330, 0.08f } }, 0.40f },
    /* READ   */ { { { 880, 0.04f } }, 0.28f },
    /* WRITE  */ { { { 590, 0.04f }, { 780, 0.05f } }, 0.32f },
    /* GATE   */ { { { 220, 0.05f }, { 330, 0.05f }, { 440, 0.08f } }, 0.38f },
    /* PORTAL */ { { { 400, 0.03f }, { 600, 0.03f }, { 900, 0.03f }, { 1350, 0.05f } }, 0.35f },
    /* ERROR  */ { { { 220, 0.10f }, { 0, 0.02f }, { 165, 0.10f }, { 0, 0.02f }, { 110, 0.22f } }, 0.50f },
    /* WIN    */ { { { 523, 0.08f }, { 659, 0.08f }, { 784, 0.08f }, { 1047, 0.12f }, { 784, 0.08f }, { 1047, 0.28f } }, 0.45f },
    /* STAR   */ { { { 1047, 0.05f }, { 1568, 0.12f } }, 0.40f },
};

static Sound s_sounds[SFX_COUNT];
static Sound s_bgm[5];                      // 每個系列一段配樂（FxMusic 第一次呼叫時才算）
static bool  s_bgmReady = false;
static bool  s_audio = false;               // 音效裝置打開了（沒有喇叭的電腦就一直是 false，遊戲照常）
static bool  s_soundOn = true;

static Sound MakeSound(const SfxDef& d) {
    const int RATE = 22050;
    std::vector<short> pcm;
    float phase = 0;
    for (const Note& n : d.notes) {
        int count = (int)(n.sec * RATE);
        for (int i = 0; i < count; i++) {
            float env = std::fmin(1.0f, (count - i) / (RATE * 0.012f));     // 每個音最後 12 ms 淡出，才不會有爆音
            phase += n.freq / RATE;
            phase -= std::floor(phase);
            float v = n.freq > 0 ? (phase < 0.5f ? 1.0f : -1.0f) : 0.0f;
            pcm.push_back((short)(v * env * 9000));
        }
    }
    Wave w{};
    w.frameCount = (unsigned)pcm.size();
    w.sampleRate = RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = pcm.data();
    Sound s = LoadSoundFromWave(w);         // 會複製一份，pcm 可以放掉
    SetSoundVolume(s, d.volume);
    return s;
}

void FxInitAudio() {
    std::string text;
    if (ReadTextFile(SETTINGS_PATH, text))
        for (auto& line : SplitLines(text)) if (Trim(line) == "sound off") s_soundOn = false;
    InitAudioDevice();
    s_audio = IsAudioDeviceReady();
    if (!s_audio) return;
    for (int i = 0; i < SFX_COUNT; i++) s_sounds[i] = MakeSound(SFX[i]);
}

void FxCloseAudio() {
    if (!s_audio) return;
    for (auto& s : s_sounds) UnloadSound(s);
    if (s_bgmReady) for (auto& s : s_bgm) UnloadSound(s);
    CloseAudioDevice();
    s_audio = false;
}

void FxPlay(int sfx) {
    if (s_audio && s_soundOn) PlaySound(s_sounds[sfx]);
}

bool FxSoundOn() { return s_soundOn; }

void FxToggleSound(App& a) {
    s_soundOn = !s_soundOn;
    if (!a.noSave) {
        std::filesystem::create_directories("saves");
        std::string text, out;                              // 其他設定（lang …）留著
        if (ReadTextFile(SETTINGS_PATH, text))
            for (auto& line : SplitLines(text))
                if (!Trim(line).empty() && Trim(line).rfind("sound ", 0) != 0) out += Trim(line) + "\n";
        WriteTextFile(SETTINGS_PATH, out + (s_soundOn ? "sound on\n" : "sound off\n"));
    }
    FxPlay(SFX_PICK);
}

// ---------------------------------------------------------------- 補間移動
constexpr float SHAKE_SEC = 0.35f;          // 出錯：畫面震動
constexpr float FAULT_SEC = 0.6f;           // 出錯：多久之後才跳出錯誤視窗
constexpr float STILL = 1000;
constexpr float FLOW_SEC = 0.5f;
constexpr float TAPE_H = 30;               // 跟 render.cpp 的 TAPE_ROW 一樣高            // 資料流動畫飛一趟要幾秒               // 演出全部播完的時間點

static int TileAt(const GameState& s, int x, int y) { return s.map[y * MAP_STRIDE + x] & TILE_TYPE_MASK; }

// 從 p 走到 (x, y) 可以用滑的嗎？傳送門是跳過去的，不畫中間
static bool CanSlide(const GameState& p, int x, int y) {
    int dx = x - p.rx, dy = y - p.ry, dist = std::abs(dx) + std::abs(dy);
    if (dist <= 1) return true;
    if (TileAt(g_state, x, y) == T_PORTAL) return false;
    if (dx != 0 && dy != 0) return dist == 2;           // 走一格又被輸送帶推一格
    // 同一條直線：中間每一格都要能走過（冰面滑行、輸送帶）；有牆就是傳送過去的
    int sx = (dx > 0) - (dx < 0), sy = (dy > 0) - (dy < 0);
    for (int i = 1; i < dist; i++) {
        int t = TileAt(p, p.rx + sx * i, p.ry + sy * i);
        if (t == T_WALL || t == T_PORTAL) return false;
    }
    return true;
}

void FxReset(App& a) { a.fx = Fx{}; }

// 剛執行的這一塊是不是 call <機器人程序>；是就回傳 BI_*，不是回傳 -1
static int BuiltinJustRun() {
    if (g_state.curIP >= g_ninstr) return -1;
    const Insn& in = g_code[g_state.curIP];
    return in.op == OP_CALL && in.dst.kind == OPK_BUILTIN ? in.dst.val : -1;
}

void FxStep(App& a, const GameState& prev, bool animate, float sec, float elapsed) {
    Fx& fx = a.fx;
    const bool slide = CanSlide(prev, g_state.rx, g_state.ry);
    fx.dur = 0;
    if (animate) {
        fx.dur = sec;
        fx.t = elapsed;
        fx.fromX = slide ? prev.rx : g_state.rx;
        fx.fromY = slide ? prev.ry : g_state.ry;
        fx.fromDir = prev.rdir;
        for (int i = 0; i < MAX_ENEMIES; i++) fx.fromEnemy[i] = prev.enemies[i];
    }

    if (g_state.status == ST_FAULT) return;             // 出錯的聲音在 FxFinish
    const bool moved = prev.rx != g_state.rx || prev.ry != g_state.ry;
    int sfx = -1;
    switch (BuiltinJustRun()) {
    case BI_FORWARD:   sfx = SFX_STEP; break;
    case BI_TURNLEFT:
    case BI_TURNRIGHT: sfx = SFX_TURN; break;
    case BI_PICK:      sfx = SFX_PICK; break;
    case BI_DROP:      sfx = SFX_DROP; break;
    case BI_READINT:   if (g_state.inPos != prev.inPos) sfx = SFX_READ; break;
    case BI_WRITEINT:  sfx = SFX_WRITE; break;
    case BI_UNLOCK:    sfx = SFX_GATE; break;
    }
    if (moved && !slide) sfx = SFX_PORTAL;
    else if (moved && TileAt(g_state, g_state.rx, g_state.ry) == T_SWITCH) sfx = SFX_GATE;
    if (sfx >= 0) FxPlay(sfx);

    // 資料流動畫
    const Insn& ran = g_code[g_state.curIP < g_ninstr ? g_state.curIP : 0];
    Flow& f = fx.flow;
    f = Flow{};
    switch (BuiltinJustRun()) {
    case BI_READINT:  if (g_state.inPos != prev.inPos) { f.kind = FLOW_READ; f.text = std::to_string((int16_t)g_state.regs[R_AX]); } break;
    case BI_WRITEINT: f.kind = FLOW_WRITE; f.text = std::to_string((int16_t)g_state.regs[R_AX]); break;
    }
    if (g_state.curIP < g_ninstr && (ran.op == OP_PUSH || ran.op == OP_POP)) {
        const bool push = ran.op == OP_PUSH;
        const GameState& at = push ? g_state : prev;                 // PUSH：新的 SP 指著剛放進去的字；POP：舊的 SP 指著要取的字
        unsigned sp = at.regs[R_SP] & 0xFFFF;
        if (sp + 1 < MEM_SIZE) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "%04X", at.mem[sp] | (at.mem[sp + 1] << 8));
            f.kind = push ? FLOW_PUSH : FLOW_POP;
            f.text = buf;
            f.reg = ran.dst.kind == OPK_REG && ran.dst.reg < 8 ? ran.dst.reg : R_AX;
        }
    }
}

static float MoveK(const Fx& fx) { return fx.dur > 0 ? std::fmin(fx.t / fx.dur, 1.0f) : 1.0f; }

RobotPose FxRobotPose(const App& a) {
    const Fx& fx = a.fx;
    const float k = MoveK(fx), to = (g_state.rdir & 3) * 90.0f - 90.0f;      // robot.png 朝右 = 0 度
    if (k >= 1) return { (float)g_state.rx, (float)g_state.ry, to };
    int turn = ((g_state.rdir - fx.fromDir) & 3);       // 0、1（右轉）、2、3（左轉）
    float back = turn == 3 ? 90.0f : -90.0f * turn;     // 從哪個角度轉過來：走近的那一邊
    return { fx.fromX + (g_state.rx - fx.fromX) * k, fx.fromY + (g_state.ry - fx.fromY) * k, to + back * (1 - k) };
}

Vector2 FxEnemyPos(const App& a, int i) {
    const Enemy &to = g_state.enemies[i], &from = a.fx.fromEnemy[i];
    const float k = MoveK(a.fx);
    if (k >= 1 || std::abs(to.ex - from.ex) + std::abs(to.ey - from.ey) > 1) return { (float)to.ex, (float)to.ey };
    return { from.ex + (to.ex - from.ex) * k, from.ey + (to.ey - from.ey) * k };
}

// ---------------------------------------------------------------- 出錯、過關演出
static float TrailSec(const Fx& fx) { return std::fmin(1.2f, 0.4f + fx.trailLen * 0.03f); }
static float WinSec(const Fx& fx) { return TrailSec(fx) + 0.4f; }              // 電流跑完，插槽再亮一下

void FxFinish(App& a) {
    Fx& fx = a.fx;
    const bool won = g_state.status == ST_WON;
    fx.endT = a.noSave && a.fxFreeze < 0 ? STILL : 0;   // 截圖模式：直接是播完的樣子
    if (won) {
        // 走過的路線：history 是每一步之前的狀態，最後再加上現在的位置
        const GameState* prev = nullptr;
        auto add = [&](const GameState& s) {
            if (prev && prev->rx == s.rx && prev->ry == s.ry) { prev = &s; return; }
            bool jump = false;
            if (prev) {
                int dx = s.rx - prev->rx, dy = s.ry - prev->ry;
                jump = TileAt(s, s.rx, s.ry) == T_PORTAL && std::abs(dx) + std::abs(dy) > 1;
                int sx = (dx > 0) - (dx < 0), sy = (dy > 0) - (dy < 0), dist = std::abs(dx) + std::abs(dy);
                if (!jump && dist > 2 && dx != 0 && dy != 0) jump = true;
                for (int i = 1; !jump && (dx == 0 || dy == 0) && i < dist; i++)
                    if (TileAt(s, prev->rx + sx * i, prev->ry + sy * i) == T_WALL) jump = true;
                if (!jump) fx.trailLen += std::sqrt((float)(dx * dx + dy * dy));
            }
            fx.trail.push_back({ (float)s.rx, (float)s.ry, jump });
            prev = &s;
        };
        for (const GameState& s : a.history) add(s);
        add(g_state);
    }
    FxPlay(won ? SFX_WIN : SFX_ERROR);
}

bool FxDone(const App& a) {
    return a.fx.endT >= (g_state.status == ST_WON ? WinSec(a.fx) : FAULT_SEC);
}

void FxSkip(App& a) { a.fx.skip = true; }               // 下一幀才跳完：這一幀的 Enter 不會按到結算視窗

void FxUpdate(App& a) {
    Fx& fx = a.fx;
    if (a.fxFreeze >= 0) {                              // --fx：停在指定的時間點
        fx.t = a.fxFreeze;
        fx.flow.t = a.fxFreeze;
        if (fx.endT >= 0) fx.endT = a.fxFreeze;
        return;
    }
    const float dt = std::fmin(GetFrameTime(), 0.1f);
    if (fx.flow.kind) { fx.flow.t += dt; if (fx.flow.t > FLOW_SEC) fx.flow.kind = FLOW_NONE; }
    if (fx.dur > 0) fx.t += dt;
    if (fx.endT < 0 || fx.endT >= STILL) return;
    fx.endT += dt;
    if (fx.skip) {
        fx.skip = false;
        if (!FxDone(a)) fx.endT = g_state.status == ST_WON ? WinSec(fx) : FAULT_SEC;
    }
    // 結算視窗打開後，星星一顆一顆跳出來
    if (a.showResult && g_state.status == ST_WON)
        while (fx.starsPlayed < g_state.stars && FxStarScale(a, fx.starsPlayed) > 0) { fx.starsPlayed++; FxPlay(SFX_STAR); }
}

// 第 i 顆星星現在多大：0 = 還沒出現，剛出現時 1.7 倍，很快縮回 1
float FxStarScale(const App& a, int i) {
    float t = a.fx.endT - WinSec(a.fx) - 0.2f - i * 0.28f;
    if (t <= 0) return 0;
    return 1 + 0.7f * std::fmax(0.0f, 1 - t / 0.16f);
}

Vector2 FxShake(const App& a) {
    const float t = a.fx.endT;
    if (g_state.status != ST_FAULT || t < 0 || t >= SHAKE_SEC) return { 0, 0 };
    const float amp = 7 * (1 - t / SHAKE_SEC);
    return { std::round(amp * std::sin(t * 95)), std::round(amp * 0.6f * std::cos(t * 71)) };
}

// 機器人的顏色：出錯時紅白閃三下，之後停在淡紅色
Color FxRobotTint(const App& a) {
    if (g_state.status != ST_FAULT || a.fx.endT < 0) return WHITE;
    if (a.fx.endT < FAULT_SEC && std::fmod(a.fx.endT, 0.2f) >= 0.1f) return WHITE;
    return { 255, 80, 80, 255 };
}

// 過關：電流沿走過的路線跑一圈，跑到之後終點（CPU 插槽）亮起來。畫在格子上面、機器人下面
void FxDrawWin(const App& a, float ox, float oy, float s) {
    const Fx& fx = a.fx;
    if (g_state.status != ST_WON || fx.endT < 0 || fx.trail.empty()) return;
    auto center = [&](float x, float y) { return Vector2{ ox + (x + 0.5f) * s, oy + (y + 0.5f) * s }; };
    float left = fx.trailLen * std::fmin(1.0f, fx.endT / TrailSec(fx));
    Vector2 head = center(fx.trail[0].x, fx.trail[0].y);
    const Color glow = Fade(ui::ACCENT, 0.28f), core = ui::ACCENT;
    for (size_t i = 1; i < fx.trail.size(); i++) {
        const TrailPoint &p = fx.trail[i - 1], &q = fx.trail[i];
        if (!q.jump) {
            float len = std::sqrt((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
            float k = len > 0 ? std::fmin(1.0f, left / len) : 1.0f;
            Vector2 from = center(p.x, p.y);
            head = center(p.x + (q.x - p.x) * k, p.y + (q.y - p.y) * k);
            DrawLineEx(from, head, s * 0.22f, glow);
            DrawLineEx(from, head, std::fmax(2.0f, s * 0.07f), core);
            DrawCircleV(head, std::fmax(1.0f, s * 0.035f), core);               // 補滿轉角
            left -= len;
            if (left <= 0.0001f && k < 1) break;
        } else head = center(q.x, q.y);
    }
    float lit = fx.endT - TrailSec(fx);
    if (lit < 0) {
        DrawCircleV(head, s * 0.26f, Fade(ui::ACCENT, 0.35f));
        DrawCircleV(head, s * 0.12f, WHITE);
        return;
    }
    // 終點：一圈光往外擴散，之後留著淡淡的光
    Vector2 c = center(g_state.rx, g_state.ry);
    float k = std::fmin(1.0f, lit / 0.4f);
    DrawRectangleRec({ c.x - s / 2, c.y - s / 2, s, s }, Fade(ui::C_YELLOW, 0.55f - 0.25f * k));
    if (k < 1) DrawRing(c, s * (0.5f + k), s * (0.6f + k), 0, 360, 36, Fade(ui::C_YELLOW, 1 - k));
    DrawRectangleLinesEx({ c.x - s / 2, c.y - s / 2, s, s }, 3, ui::C_YELLOW);
}

// ---------------------------------------------------------------- 資料流動畫
// 數字從紙帶飛進 AX、從 AX 飛上紙帶、暫存器 ↔ 堆疊。飛的時候在起點留一個淡淡的影子
static Vector2 RegCenter(Rectangle regs, int reg) {
    static const int order[8] = { R_AX, R_BX, R_CX, R_DX, R_SI, R_DI, R_BP, R_SP };      // 跟 DrawRegisterPanel 一樣
    int i = 0;
    for (int k = 0; k < 8; k++) if (order[k] == reg) i = k;
    return { regs.x + 14 + (i % 4) * 128 + 62, regs.y + 36 + (i / 4) * 54 + 10 };
}

void FxDrawFlow(const App& a, Rectangle regs, Rectangle tape, Rectangle mem) {
    const Flow& f = a.fx.flow;
    if (f.kind == FLOW_NONE) return;
    const bool hasIn = g_level.ninputs > 0;
    Vector2 inPt  = { tape.x + 110, tape.y + 5 + TAPE_H / 2 };
    Vector2 outPt = { tape.x + 110, tape.y + 5 + (hasIn ? TAPE_H : 0) + TAPE_H / 2 };
    Vector2 stack = { mem.x + mem.width / 2, mem.y + mem.height / 2 };
    Vector2 reg = RegCenter(regs, f.reg), from, to;
    const char* tag = nullptr;
    switch (f.kind) {
    case FLOW_READ:  from = inPt;  to = RegCenter(regs, R_AX); tag = "IN"; break;
    case FLOW_WRITE: from = RegCenter(regs, R_AX); to = outPt; tag = "OUT"; break;
    case FLOW_PUSH:  from = reg;   to = stack; tag = "PUSH"; break;
    default:         from = stack; to = reg;   tag = "POP"; break;
    }
    float k = std::fmin(1.0f, f.t / FLOW_SEC);
    float e = 1 - (1 - k) * (1 - k);                    // 先快後慢
    Vector2 p = { from.x + (to.x - from.x) * e, from.y + (to.y - from.y) * e - 26 * std::sin(k * 3.14159f) };
    const Color col = f.kind == FLOW_READ ? ui::ACCENT : f.kind == FLOW_WRITE ? ui::C_GREEN : ui::C_ORANGE;
    DrawLineEx(from, p, 2, Fade(col, 0.25f));
    int w = MeasureText(f.text.c_str(), ui::FONT) + 16;
    Rectangle b = { p.x - w / 2.0f, p.y - 13, (float)w, 26 };
    float alpha = k > 0.8f ? 1 - (k - 0.8f) / 0.2f * 0.5f : 1;
    DrawRectangleRounded(b, 0.4f, 6, Fade(col, 0.95f * alpha));
    DrawRectangleRoundedLinesEx(b, 0.4f, 6, 2, Fade(WHITE, alpha));
    DrawText(f.text.c_str(), (int)b.x + 8, (int)b.y + 3, ui::FONT, Fade(BLACK, alpha));
    DrawText(tag, (int)(p.x - MeasureText(tag, 10) / 2), (int)b.y - 12, 10, Fade(col, alpha));
    // 目的地閃一下
    Vector2 d = to;
    float flash = k > 0.85f ? (k - 0.85f) / 0.15f : 0;
    if (flash > 0) DrawRing(d, 8 + flash * 14, 10 + flash * 14, 0, 360, 24, Fade(col, 1 - flash));
}

// ---------------------------------------------------------------- 跳躍：這一步會不會跳
bool FxJumpInfo(const App& a, JumpInfo& out) {
    if (!a.prepared || g_state.status > ST_RUNNING || g_state.vip >= a.prog.code.size()) return false;
    const Block& blk = a.prog.code[g_state.vip];
    const int op = blk.insn.op;
    if (op < OP_JMP || op > OP_LOOPNE) return false;
    const uint16_t fl = g_state.vflags;
    const bool cf = fl & F_CF, zf = fl & F_ZF, sf = fl & F_SF, of = fl & F_OF, pf = fl & F_PF;
    std::string name = blk.mnemonic;
    for (auto& c : name) c = (char)std::toupper((unsigned char)c);
    out = JumpInfo{};
    bool t = true;
    std::string cond;
    switch (op) {
    case OP_JMP: cond = "always"; break;
    case OP_JO:  out.flagMask = F_OF; t = of;  cond = "OF = 1"; break;
    case OP_JNO: out.flagMask = F_OF; t = !of; cond = "OF = 0"; break;
    case OP_JB:  out.flagMask = F_CF; t = cf;  cond = "CF = 1"; break;
    case OP_JAE: out.flagMask = F_CF; t = !cf; cond = "CF = 0"; break;
    case OP_JE:  out.flagMask = F_ZF; t = zf;  cond = "ZF = 1"; break;
    case OP_JNE: out.flagMask = F_ZF; t = !zf; cond = "ZF = 0"; break;
    case OP_JBE: out.flagMask = F_CF | F_ZF; t = cf || zf;   cond = "CF = 1 or ZF = 1"; break;
    case OP_JA:  out.flagMask = F_CF | F_ZF; t = !cf && !zf; cond = "CF = 0, ZF = 0"; break;
    case OP_JS:  out.flagMask = F_SF; t = sf;  cond = "SF = 1"; break;
    case OP_JNS: out.flagMask = F_SF; t = !sf; cond = "SF = 0"; break;
    case OP_JP:  out.flagMask = F_PF; t = pf;  cond = "PF = 1"; break;
    case OP_JNP: out.flagMask = F_PF; t = !pf; cond = "PF = 0"; break;
    case OP_JL:  out.flagMask = F_SF | F_OF; t = sf != of; cond = "SF != OF"; break;
    case OP_JGE: out.flagMask = F_SF | F_OF; t = sf == of; cond = "SF = OF"; break;
    case OP_JLE: out.flagMask = F_SF | F_OF | F_ZF; t = zf || sf != of;  cond = "ZF = 1 or SF != OF"; break;
    case OP_JG:  out.flagMask = F_SF | F_OF | F_ZF; t = !zf && sf == of; cond = "ZF = 0, SF = OF"; break;
    default: {                                          // LOOP 系列：CX 先減 1，不是 0 才跳
        const bool cxLeft = (uint16_t)(g_state.regs[R_CX] - 1) != 0;
        out.usesCx = true;
        if (op == OP_LOOP) { t = cxLeft; cond = "CX - 1 != 0"; }
        else if (op == OP_LOOPE) { out.flagMask = F_ZF; t = cxLeft && zf; cond = "CX - 1 != 0, ZF = 1"; }
        else { out.flagMask = F_ZF; t = cxLeft && !zf; cond = "CX - 1 != 0, ZF = 0"; }
    }
    }
    out.taken = t;
    out.head = name + "  (" + cond + ")";
    out.result = t ? "-> jump" : "-> no jump";
    return true;
}

// ---------------------------------------------------------------- 配樂
// 啟動時用方波算出每個系列一段 5–6 秒的循環（和弦進行 + 低音 + 琶音），播完再播一次。
// 順序：main、user、dev、earth、you。F3 關音效時一起關掉
struct Theme { float base, step; float chords[4][3]; float duty; };
static const Theme THEMES[5] = {
    /* main  */ { 110.0f, 0.20f, { { 0, 3, 7 }, { -4, 0, 3 }, { 3, 7, 10 }, { -2, 2, 5 } }, 0.50f },
    /* user  */ { 146.8f, 0.17f, { { 0, 3, 7 }, { 5, 8, 12 }, { 3, 7, 10 }, { -2, 2, 5 } }, 0.50f },
    /* dev   */ { 164.8f, 0.14f, { { 0, 3, 7 }, { -4, 0, 3 }, { -2, 2, 5 }, { -5, -1, 2 } }, 0.25f },
    /* earth */ { 130.8f, 0.22f, { { 0, 4, 7 }, { -5, -1, 2 }, { -3, 0, 4 }, { -7, -3, 0 } }, 0.50f },
    /* you   */ { 98.0f, 0.18f, { { 0, 3, 7 }, { -4, 0, 3 }, { -7, -4, 0 }, { -5, -1, 2 } }, 0.25f },
};
constexpr float BGM_VOLUME = 0.16f;
static int   s_bgmCur = -1;

static Sound MakeTheme(const Theme& th) {
    const int RATE = 22050, STEPS = 32;
    const int per = (int)(th.step * RATE);
    static const int arp[8] = { 0, 1, 2, 1, 0, 2, 1, 2 };
    std::vector<short> pcm;
    pcm.reserve((size_t)per * STEPS);
    float pb = 0, pl = 0;
    for (int s = 0; s < STEPS; s++) {
        const float* ch = th.chords[s / 8];
        float fb = th.base * std::pow(2.0f, ch[0] / 12.0f) * 0.5f;                       // 低音：根音再低八度，每兩步換一下
        float fl = th.base * std::pow(2.0f, ch[arp[s % 8]] / 12.0f) * 2.0f;               // 琶音：高八度
        const bool bassOn = s % 2 == 0;
        for (int i = 0; i < per; i++) {
            float pos = (float)i / per;
            float eb = bassOn ? std::fmax(0.0f, 1 - pos * 0.9f) : 0.0f;
            float el = std::fmax(0.0f, 1 - pos) * std::fmin(1.0f, i / (RATE * 0.004f));
            pb += fb / RATE; pb -= std::floor(pb);
            pl += fl / RATE; pl -= std::floor(pl);
            float vb = (pb < 0.5f ? 1.0f : -1.0f) * eb * 0.55f;
            float vl = (pl < th.duty ? 1.0f : -1.0f) * el * 0.30f;
            pcm.push_back((short)((vb + vl) * 9000));
        }
    }
    Wave w{};
    w.frameCount = (unsigned)pcm.size();
    w.sampleRate = RATE; w.sampleSize = 16; w.channels = 1;
    w.data = pcm.data();
    Sound s = LoadSoundFromWave(w);
    SetSoundVolume(s, BGM_VOLUME);
    return s;
}

void FxMusic(int series) {
    if (!s_audio) return;
    if (!s_bgmReady) { for (int i = 0; i < 5; i++) s_bgm[i] = MakeTheme(THEMES[i]); s_bgmReady = true; }
    if (!s_soundOn || series < 0) series = -1; else series %= 5;
    if (series != s_bgmCur) {
        if (s_bgmCur >= 0) StopSound(s_bgm[s_bgmCur]);
        s_bgmCur = series;
    }
    if (s_bgmCur >= 0 && !IsSoundPlaying(s_bgm[s_bgmCur])) PlaySound(s_bgm[s_bgmCur]);
}
