// =============================================================================
//  render.cpp — DrawMap / DrawPanels：地圖、暫存器面板、記憶體視窗
//  只讀 g_state / g_level，不改任何遊戲狀態。
//  優先載入 assets/themes/{user|dev|earth}/ 與 assets/tiles/*.png 像素貼圖。
// =============================================================================
#include "game.h"
#include "ui.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <map>
#include <string>

using namespace ui;

// ---------------------------------------------------------------- 貼圖載入
struct ThemeTextures {
    Texture2D floor[2]{};
    Texture2D wall[2]{};
    Texture2D wallInner{};              // 四周八格都是牆的牆（大片牆的內部）
    Texture2D voidBg{};                 // deco: 的留白 _
};

struct TileTextures {
    bool loaded = false;
    ThemeTextures themes[3]{}; // 0 = user, 1 = dev, 2 = earth
    Texture2D floor{}, wall{}, exitSlot{}, robot{};
    Texture2D bit{}, packet{}, slot{}, portal{};
    Texture2D door{}, doorOpen{}, sw{}, lock{};
    Texture2D ice{}, belt{}, input{}, virus{};
    Texture2D wallInner{}, voidBg{};
};

static TileTextures g_tex;

static Texture2D TryLoadTile(const char* path) {
    if (!FileExists(path)) return Texture2D{};
    Texture2D t = LoadTexture(path);
    if (t.id != 0) SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

static int ThemeForApp(const App& a) {
    if (a.cur < 0 || a.cur >= (int)a.set.levels.size()) return -1;
    int si = a.set.levels[a.cur].series;
    if (si < 0 || si >= (int)a.set.series.size()) return -1;
    const std::string& id = a.set.series[si].id;
    if (id == "user")  return 0; // 古老青苔矽晶遺跡
    if (id == "dev")   return 1; // 賽博紫霓虹匯流排
    if (id == "earth") return 2; // 深空探測器
    return -1;                   // main / 其他系列使用 assets/tiles/ 預設貼圖
}

static void EnsureTexturesLoaded() {
    if (g_tex.loaded) return;
    g_tex.loaded   = true;
    static const char* tnames[3] = { "user", "dev", "earth" };
    for (int i = 0; i < 3; i++) {
        char p[96];
        std::snprintf(p, sizeof p, "assets/themes/%s/floor.png",  tnames[i]); g_tex.themes[i].floor[0] = TryLoadTile(p);
        std::snprintf(p, sizeof p, "assets/themes/%s/floor2.png", tnames[i]); g_tex.themes[i].floor[1] = TryLoadTile(p);
        std::snprintf(p, sizeof p, "assets/themes/%s/wall.png",   tnames[i]); g_tex.themes[i].wall[0]  = TryLoadTile(p);
        std::snprintf(p, sizeof p, "assets/themes/%s/wall2.png",  tnames[i]); g_tex.themes[i].wall[1]  = TryLoadTile(p);
        std::snprintf(p, sizeof p, "assets/themes/%s/wall_inner.png", tnames[i]); g_tex.themes[i].wallInner = TryLoadTile(p);
        std::snprintf(p, sizeof p, "assets/themes/%s/void.png",   tnames[i]); g_tex.themes[i].voidBg   = TryLoadTile(p);
    }
    g_tex.wallInner = TryLoadTile("assets/tiles/wall_inner.png");
    g_tex.voidBg    = TryLoadTile("assets/tiles/void.png");
    g_tex.floor    = TryLoadTile("assets/tiles/floor.png");
    g_tex.wall     = TryLoadTile("assets/tiles/wall.png");
    g_tex.exitSlot = TryLoadTile("assets/tiles/exit.png");
    g_tex.robot    = TryLoadTile("assets/tiles/robot.png");
    g_tex.bit      = TryLoadTile("assets/tiles/bit.png");
    g_tex.packet   = TryLoadTile("assets/tiles/packet.png");
    g_tex.slot     = TryLoadTile("assets/tiles/slot.png");
    g_tex.portal   = TryLoadTile("assets/tiles/portal.png");
    g_tex.door     = TryLoadTile("assets/tiles/door.png");
    g_tex.doorOpen = TryLoadTile("assets/tiles/door_open.png");
    g_tex.sw       = TryLoadTile("assets/tiles/switch.png");
    g_tex.lock     = TryLoadTile("assets/tiles/lock.png");
    g_tex.ice      = TryLoadTile("assets/tiles/ice.png");
    g_tex.belt     = TryLoadTile("assets/tiles/belt.png");
    g_tex.input    = TryLoadTile("assets/tiles/input.png");
    g_tex.virus    = TryLoadTile("assets/tiles/virus.png");
}

static void DrawTex(Texture2D t, float x, float y, float s, float angleDeg = 0.0f, Color tint = WHITE) {
    Rectangle src = { 0, 0, (float)t.width, (float)t.height };
    Rectangle dst = { x + s * 0.5f, y + s * 0.5f, s, s };
    DrawTexturePro(t, src, dst, { s * 0.5f, s * 0.5f }, angleDeg, tint);
}

static Vector2 DirVec(int dir) {
    switch (dir & 3) {
    case DIR_UP:    return { 0, -1 };
    case DIR_RIGHT: return { 1, 0 };
    case DIR_DOWN:  return { 0, 1 };
    default:        return { -1, 0 };
    }
}

// 箭頭（輸送帶、機器人面向）
static void Arrow(float cx, float cy, float size, int dir, Color c) {
    Vector2 d = DirVec(dir), n = { -d.y, d.x };
    Vector2 tip = { cx + d.x * size, cy + d.y * size };
    Vector2 b1 = { cx - d.x * size * 0.6f + n.x * size * 0.8f, cy - d.y * size * 0.6f + n.y * size * 0.8f };
    Vector2 b2 = { cx - d.x * size * 0.6f - n.x * size * 0.8f, cy - d.y * size * 0.6f - n.y * size * 0.8f };
    Tri(tip, b1, b2, c);
}

// ---------------------------------------------------------------- 一格
// 記憶體映射的門（地圖 H，顏色 F）：青色的柵欄，上面寫位址
static void DrawMmioGate(float x, float y, float s, bool open) {
    const Color c = { 80, 220, 255, 255 };
    float m = s * 0.12f;
    if (open) DrawRectangleLinesEx({ x + 2, y + 2, s - 4, s - 4 }, 1, Fade(c, 0.6f));
    else for (int i = 0; i < 4; i++) DrawRectangleRec({ x + m + i * (s - 2 * m) / 4, y + 2, 4, s - 4 }, c);
    int fs = std::max(8, (int)(s * 0.26f));
    const char* t = "0380";
    DrawRectangleRec({ x + s / 2 - MeasureText(t, fs) / 2.0f - 2, y + s / 2 - fs / 2.0f - 1, MeasureText(t, fs) + 4.0f, fs + 2.0f }, Fade(BLACK, 0.7f));
    DrawText(t, (int)(x + s / 2 - MeasureText(t, fs) / 2.0f), (int)(y + s / 2 - fs / 2.0f), fs, c);
}

static void DrawTile(uint8_t cell, int theme, int gx, int gy, float x, float y, float s) {
    int type = cell & TILE_TYPE_MASK, param = cell >> 4;
    float m = s * 0.12f;                                  // 內縮

    // 底：電路板（依主題選 floor / floor2）
    Texture2D ft = g_tex.floor;
    Texture2D wt = g_tex.wall;
    if (theme >= 0 && theme < 3) {
        const ThemeTextures& th = g_tex.themes[theme];
        int fidx = ((gx * 13 + gy * 7) % 4 == 0) ? 1 : 0;
        if (th.floor[fidx].id != 0) ft = th.floor[fidx];
        else if (th.floor[0].id != 0) ft = th.floor[0];

        int widx = ((gx * 11 + gy * 17) % 3 == 0) ? 1 : 0;
        if (th.wall[widx].id != 0) wt = th.wall[widx];
        else if (th.wall[0].id != 0) wt = th.wall[0];
    }

    if (ft.id != 0) {
        DrawTex(ft, x, y, s);
    } else {
        DrawRectangleRec({ x, y, s, s }, PCB);
        DrawLineEx({ x, y + s * 0.5f }, { x + s, y + s * 0.5f }, 1, PCB_LINE);
        DrawLineEx({ x + s * 0.5f, y }, { x + s * 0.5f, y + s }, 1, PCB_LINE);
    }

    switch (type) {
    case T_WALL: {                                        // 晶片（依主題選 wall / wall2）
        if (wt.id != 0) { DrawTex(wt, x, y, s); break; }
        DrawRectangleRec({ x + 2, y + 2, s - 4, s - 4 }, { 40, 44, 56, 255 });
        DrawRectangleLinesEx({ x + 2, y + 2, s - 4, s - 4 }, 1, { 70, 76, 96, 255 });
        for (int i = 1; i <= 3; i++) {
            float p = y + s * i / 4.0f;
            DrawRectangleRec({ x, p - 1, 3, 3 }, { 150, 150, 160, 255 });
            DrawRectangleRec({ x + s - 3, p - 1, 3, 3 }, { 150, 150, 160, 255 });
        }
        break;
    }
    case T_BIT:                                           // 資料位元
        if (g_tex.bit.id != 0) { DrawTex(g_tex.bit, x + s * 0.1f, y + s * 0.1f, s * 0.8f); break; }
        DrawPoly({ x + s / 2, y + s / 2 }, 4, s * 0.22f, 45, ACCENT_DEFAULT);   // 格子圖示不跟主題換
        DrawPoly({ x + s / 2, y + s / 2 }, 4, s * 0.12f, 45, WHITE);
        break;
    case T_PACKET:                                        // 封包
        if (g_tex.packet.id != 0) { DrawTex(g_tex.packet, x + s * 0.1f, y + s * 0.1f, s * 0.8f); break; }
        DrawRectangleRec({ x + s * 0.25f, y + s * 0.25f, s * 0.5f, s * 0.5f }, C_ORANGE);
        DrawRectangleRec({ x + s * 0.25f, y + s * 0.45f, s * 0.5f, s * 0.08f }, { 120, 70, 20, 255 });
        break;
    case T_SLOT:                                          // 插槽
        if (g_tex.slot.id != 0) {
            DrawTex(g_tex.slot, x, y, s);
            if ((param & 1) && g_tex.packet.id != 0) DrawTex(g_tex.packet, x + s * 0.15f, y + s * 0.15f, s * 0.7f);
            break;
        }
        DrawRectangleLinesEx({ x + m, y + m, s - 2 * m, s - 2 * m }, 2, C_YELLOW);
        if (param & 1) DrawRectangleRec({ x + s * 0.25f, y + s * 0.25f, s * 0.5f, s * 0.5f }, C_ORANGE);
        break;
    case T_EXIT: {                                        // CPU 插座
        if (g_tex.exitSlot.id != 0) { DrawTex(g_tex.exitSlot, x, y, s); break; }
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 200, 160, 40, 255 });
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
            DrawRectangleRec({ x + s * (0.28f + i * 0.18f), y + s * (0.28f + j * 0.18f), 3, 3 }, { 90, 60, 10, 255 });
        break;
    }
    case T_DOOR:                                          // 閘門（關）
        if (param == (MMIO_COLOR >> 4)) { DrawMmioGate(x, y, s, false); break; }
        if (g_tex.door.id != 0) { DrawTex(g_tex.door, x, y, s); break; }
        for (int i = 0; i < 4; i++) DrawRectangleRec({ x + m + i * (s - 2 * m) / 4, y + 2, 4, s - 4 }, C_RED);
        break;
    case T_DOOR_OPEN:
        if (param == (MMIO_COLOR >> 4)) { DrawMmioGate(x, y, s, true); break; }
        if (g_tex.doorOpen.id != 0) { DrawTex(g_tex.doorOpen, x, y, s); break; }
        DrawRectangleLinesEx({ x + 2, y + 2, s - 4, s - 4 }, 1, Fade(C_RED, 0.5f));
        break;
    case T_SWITCH:                                        // 跳線開關
        if (g_tex.sw.id != 0) { DrawTex(g_tex.sw, x, y, s); break; }
        DrawRectangleRec({ x + s * 0.3f, y + s * 0.3f, s * 0.4f, s * 0.4f }, { 60, 60, 70, 255 });
        DrawRectangleRec({ x + s * 0.38f, y + s * 0.2f, s * 0.24f, s * 0.3f }, C_GREEN);
        break;
    case T_LOCK:                                          // 加密閘門
        if (g_tex.lock.id != 0) { DrawTex(g_tex.lock, x, y, s); break; }
        DrawRectangleRec({ x + 2, y + 2, s - 4, s - 4 }, { 70, 40, 110, 255 });
        DrawCircle((int)(x + s / 2), (int)(y + s * 0.42f), s * 0.12f, C_PURPLE);
        DrawRectangleRec({ x + s * 0.46f, y + s * 0.45f, s * 0.08f, s * 0.25f }, C_PURPLE);
        break;
    case T_ICE:                                           // 無摩擦匯流排
        if (g_tex.ice.id != 0) { DrawTex(g_tex.ice, x, y, s); break; }
        for (int i = 1; i <= 3; i++) DrawLineEx({ x, y + s * i / 4 }, { x + s, y + s * i / 4 }, 2, { 140, 210, 255, 200 });
        break;
    case T_PORTAL:                                        // 跳躍指標
        if (g_tex.portal.id != 0) { DrawTex(g_tex.portal, x, y, s); break; }
        DrawRing({ x + s / 2, y + s / 2 }, s * 0.18f, s * 0.32f, 0, 360, 24, C_PURPLE);
        break;
    case T_BELT: {                                        // 資料管線（belt.png 朝上 = DIR_UP）
        if (g_tex.belt.id != 0) {
            static const float beltAngles[4] = { 0.0f, 90.0f, 180.0f, -90.0f };
            DrawTex(g_tex.belt, x, y, s, beltAngles[param & 3]);
            break;
        }
        DrawRectangleRec({ x + 1, y + 1, s - 2, s - 2 }, { 30, 40, 50, 255 });
        Arrow(x + s / 2, y + s / 2, s * 0.25f, param, { 120, 200, 255, 255 });
        break;
    }
    case T_INPUT:
        if (g_tex.input.id != 0) {
            DrawTex(g_tex.input, x, y, s);
            DrawText("IN", (int)(x + s / 2 - MeasureText("IN", 14) / 2), (int)(y + s - 16), 14, WHITE);
            break;
        }
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 30, 120, 70, 255 });
        DrawText("IN", (int)(x + s / 2 - MeasureText("IN", 20) / 2), (int)(y + s / 2 - 10), 20, WHITE);
        break;
    case T_OUTPUT:
        if (g_tex.input.id != 0) {
            DrawTex(g_tex.input, x, y, s, 0.0f, { 255, 210, 160, 255 });
            DrawText("OUT", (int)(x + s / 2 - MeasureText("OUT", 12) / 2), (int)(y + s - 15), 12, C_YELLOW);
            break;
        }
        DrawRectangleRec({ x + m, y + m, s - 2 * m, s - 2 * m }, { 40, 80, 160, 255 });
        DrawText("OUT", (int)(x + s / 2 - MeasureText("OUT", 10) / 2), (int)(y + s / 2 - 5), 10, WHITE);
        break;
    }
}

// angle：朝右 = 0 度，順時針（補間轉彎時會是中間的角度）
static void DrawRobot(float x, float y, float s, float angle, bool holding, Color tint) {
    if (g_tex.robot.id != 0) {
        DrawTex(g_tex.robot, x + s * 0.06f, y + s * 0.06f, s * 0.88f, angle, tint);      // robot.png 預設朝右
        if (holding) {
            if (g_tex.packet.id != 0) DrawTex(g_tex.packet, x + s * 0.25f, y + s * 0.25f, s * 0.5f);
            else DrawRectangleRec({ x + s * 0.35f, y + s * 0.35f, s * 0.3f, s * 0.3f }, C_ORANGE);
        }
        return;
    }
    float m = s * 0.14f;
    DrawRectangleRounded({ x + m, y + m, s - 2 * m, s - 2 * m }, 0.3f, 6, { 225, 230, 240, 255 });
    DrawRectangleRoundedLinesEx({ x + m, y + m, s - 2 * m, s - 2 * m }, 0.3f, 6, 2, { 90, 100, 120, 255 });
    Vector2 d = { std::cos(angle * DEG2RAD), std::sin(angle * DEG2RAD) };
    DrawCircleV({ x + s / 2 + d.x * s * 0.18f, y + s / 2 + d.y * s * 0.18f }, s * 0.09f, ACCENT_DEFAULT);
    if (holding) DrawRectangleRec({ x + s * 0.35f, y + s * 0.35f, s * 0.3f, s * 0.3f }, C_ORANGE);
}

static void DrawVirus(float x, float y, float s) {
    if (g_tex.virus.id != 0) {
        DrawTex(g_tex.virus, x + s * 0.08f, y + s * 0.08f, s * 0.84f);
        return;
    }
    Vector2 c = { x + s / 2, y + s / 2 };
    DrawPoly(c, 8, s * 0.32f, (float)GetTime() * 90, C_RED);
    DrawCircleV(c, s * 0.18f, { 120, 20, 30, 255 });
}

// ---------------------------------------------------------------- 裝飾層（deco:）、留白、牆的內部
//  只影響畫面：組語核心不知道有這一層。找圖的順序：主題 → assets/tiles/ → 退回一般的畫法，找不到都不會當掉。
static Texture2D ThemeOr(int theme, Texture2D ThemeTextures::*field, Texture2D fallback) {
    if (theme >= 0 && theme < 3 && (g_tex.themes[theme].*field).id != 0) return g_tex.themes[theme].*field;
    return fallback;
}

// 裝飾圖（assets/deco/<檔名>），第一次用到才載入；載入失敗也記住，不會每幀重試
static Texture2D DecoTexture(const std::string& file) {
    static std::map<std::string, Texture2D> cache;
    auto it = cache.find(file);
    if (it != cache.end()) return it->second;
    Texture2D t = TryLoadTile(("assets/deco/" + file).c_str());
    cache[file] = t;
    return t;
}

static bool IsWallAt(int x, int y, int mw, int mh) {
    if (x < 0 || y < 0 || x >= mw || y >= mh) return true;                 // 地圖外當牆
    return (g_state.map[y * MAP_STRIDE + x] & TILE_TYPE_MASK) == T_WALL;   // 留白 _ 只能在牆上，所以也是牆
}

// 留白：主題的 void.png（拼接），沒有就畫面板底色
static void DrawVoid(int theme, float x, float y, float s) {
    Texture2D t = ThemeOr(theme, &ThemeTextures::voidBg, g_tex.voidBg);
    if (t.id != 0) DrawTex(t, x, y, s);
    else DrawRectangleRec({ x, y, s, s }, BG);
}

// 圖還沒畫好的裝飾：畫一個淡淡的框和字元，看得出擺在哪裡、多大
static void DrawDecoPlaceholder(const DecoDef& d, float x, float y, float s) {
    Rectangle r = { x + 3, y + 3, d.w * s - 6, d.h * s - 6 };
    DrawRectangleRec(r, Fade(BLACK, 0.35f));
    DrawRectangleLinesEx(r, 2, Fade(DIM, 0.8f));
    char c[2] = { d.ch, 0 };
    DrawText(c, (int)(r.x + 6), (int)(r.y + 4), FONT, DIM);
}

// ---------------------------------------------------------------- 地圖面板的鏡頭
//  zoom = 1 時剛好放下整張地圖；格子大小一律取整數像素（像素圖才不會糊、格子之間才不會有細縫）。
//  地圖比面板小的那一軸固定置中；比面板大的那一軸，鏡頭不會露出地圖外面。
struct PanelView { float s, ox, oy; int mw, mh; };

static float PanelFit(Rectangle r, int mw, int mh) { return std::fmin(r.width / mw, r.height / mh); }
static float PanelMaxZoom(float fit) { return std::fmax(1.0f, 96.0f / fit); }        // 最大放到一格 96 px

static float PanelCellSize(const MapCamera& c, float fit) {
    if (c.zoom <= 1.0001f) return std::fmax(1.0f, std::floor(fit));
    return std::fmax(std::floor(fit), std::round(fit * c.zoom));
}

static void PanelClamp(MapCamera& c, Rectangle r, int mw, int mh, float s) {
    float halfW = r.width / 2 / s, halfH = r.height / 2 / s;
    c.camX = mw <= 2 * halfW ? mw / 2.0f : std::fmin(std::fmax(c.camX, halfW), mw - halfW);
    c.camY = mh <= 2 * halfH ? mh / 2.0f : std::fmin(std::fmax(c.camY, halfH), mh - halfH);
}

static PanelView PanelViewOf(const MapCamera& c, Rectangle r) {
    PanelView v;
    v.mw = g_level.mapW > 0 ? g_level.mapW : 1;
    v.mh = g_level.mapH > 0 ? g_level.mapH : 1;
    v.s = PanelCellSize(c, PanelFit(r, v.mw, v.mh));
    v.ox = std::round(r.x + r.width / 2 - c.camX * v.s);
    v.oy = std::round(r.y + r.height / 2 - c.camY * v.s);
    return v;
}

static Rectangle FitButtonRect(Rectangle r) { return { r.x + r.width - 62, r.y + 8, 54, 28 }; }

// 關卡編輯器：畫一格地圖字元（地板 + 格子；@ 畫機器人、X / Y 畫病毒）
void DrawEditorCell(char c, int dir, int gx, int gy, float x, float y, float s) {
    DrawTile(T_EMPTY, 0, gx, gy, x, y, s);
    int t = MapCharTile(c);
    if (t > 0) DrawTile((uint8_t)t, 0, gx, gy, x, y, s);
    if (c == '@') DrawRobot(x, y, s, (dir & 3) * 90.0f - 90.0f, false, WHITE);
    if (c == 'X' || c == 'Y') {
        DrawVirus(x, y, s);
        DrawText(c == 'X' ? ">" : "v", (int)(x + s - 12), (int)(y + 2), 16, C_RED);
    }
}

void ResetMapCamera(App& a) {
    MapCamera& c = a.mapCam;
    c.zoom = 1;
    c.follow = true;
    c.chasing = false;
    c.centered = false;                 // 下一次畫的時候置中（關卡大小那時才確定）
    c.dragButton = -1;
    c.dragging = false;
}

void ZoomMapOnRobot(App& a, float zoom) {
    MapCamera& c = a.mapCam;
    float fit = PanelFit(RECT_MAP, g_level.mapW, g_level.mapH);
    c.zoom = std::fmin(std::fmax(zoom, 1.0f), PanelMaxZoom(fit));
    c.camX = g_state.rx + 0.5f;
    c.camY = g_state.ry + 0.5f;
    c.centered = true;
    c.follow = false;
    PanelClamp(c, RECT_MAP, g_level.mapW, g_level.mapH, PanelCellSize(c, fit));
}

void UpdateMapCamera(App& a, Rectangle r) {
    MapCamera& c = a.mapCam;
    if (g_level.mapW == 0 || g_level.mapH == 0) return;
    PanelView v = PanelViewOf(c, r);
    float fit = PanelFit(r, v.mw, v.mh);
    Vector2 mp = GetMousePosition();
    bool over = CheckCollisionPointRec(mp, r);
    bool onFit = c.zoom > 1.0001f && CheckCollisionPointRec(mp, FitButtonRect(r));

    // 滾輪：以游標為中心縮放（縮放前後游標下面是同一格）
    float wheel = over ? GetMouseWheelMove() : 0;
    if (wheel != 0) {
        float tx = (mp.x - v.ox) / v.s, ty = (mp.y - v.oy) / v.s;
        c.zoom = std::fmin(std::fmax(c.zoom * std::pow(1.15f, wheel), 1.0f), PanelMaxZoom(fit));
        float s2 = PanelCellSize(c, fit);
        c.camX = tx - (mp.x - (r.x + r.width / 2)) / s2;
        c.camY = ty - (mp.y - (r.y + r.height / 2)) / s2;
        c.chasing = false;
        PanelClamp(c, r, v.mw, v.mh, s2);
        v = PanelViewOf(c, r);
    }

    // 拖曳：左鍵、中鍵、右鍵都可以（左鍵要移動超過 4 px 才算拖曳，不然是點一下）
    static const int buttons[3] = { MOUSE_BUTTON_LEFT, MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_RIGHT };
    if (c.dragButton < 0 && over && !onFit) {
        for (int b : buttons)
            if (IsMouseButtonPressed(b)) {
                c.dragButton = b;
                c.dragging = b != MOUSE_BUTTON_LEFT;
                c.pressPos = c.lastPos = mp;
                break;
            }
    }
    if (c.dragButton >= 0) {
        if (IsMouseButtonDown(c.dragButton)) {
            if (!c.dragging && (std::fabs(mp.x - c.pressPos.x) > 4 || std::fabs(mp.y - c.pressPos.y) > 4)) c.dragging = true;
            if (c.dragging) {
                c.camX -= (mp.x - c.lastPos.x) / v.s;
                c.camY -= (mp.y - c.lastPos.y) / v.s;
                c.follow = false;
                c.chasing = false;
                PanelClamp(c, r, v.mw, v.mh, v.s);
            }
            c.lastPos = mp;
        } else {
            if (c.dragButton == MOUSE_BUTTON_LEFT && !c.dragging) {     // 點一下：兩下夠快就是雙擊
                if (GetTime() - c.lastClick < 0.35) { ResetMapCamera(a); c.lastClick = -10; }
                else c.lastClick = GetTime();
            }
            c.dragButton = -1;
            c.dragging = false;
        }
    }

    // FIT 按鈕（放大時才有）
    if (onFit && c.dragButton < 0 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) ResetMapCamera(a);
}

// 每一幀：第一次畫時置中、跟著機器人、限制在地圖範圍內
static void SyncMapCamera(App& a, Rectangle r) {
    MapCamera& c = a.mapCam;
    int mw = g_level.mapW, mh = g_level.mapH;
    float s = PanelCellSize(c, PanelFit(r, mw, mh));
    if (!c.centered) { c.camX = mw / 2.0f; c.camY = mh / 2.0f; c.centered = true; }
    if (c.follow && c.zoom > 1.0001f) {
        float halfW = r.width / 2 / s, halfH = r.height / 2 / s;
        RobotPose bot = FxRobotPose(a);
        float bx = bot.x + 0.5f, by = bot.y + 0.5f;
        if (std::fabs(bx - c.camX) > halfW * 0.7f || std::fabs(by - c.camY) > halfH * 0.7f) c.chasing = true;
        if (c.chasing) {
            float k = std::fmin(1.0f, GetFrameTime() * 6);
            c.camX += (bx - c.camX) * k;
            c.camY += (by - c.camY) * k;
            if (std::fabs(bx - c.camX) < 0.25f && std::fabs(by - c.camY) < 0.25f) c.chasing = false;
        }
    }
    PanelClamp(c, r, mw, mh, s);
}

// ---------------------------------------------------------------- 地圖面板
void DrawMapPanel(App& a, Rectangle r) {
    EnsureTexturesLoaded();
    int theme = ThemeForApp(a);
    if (g_level.mapW == 0 || g_level.mapH == 0) { DrawRectangleLinesEx(r, 2, BORDER); return; }
    SyncMapCamera(a, r);
    PanelView v = PanelViewOf(a.mapCam, r);
    const int mw = v.mw, mh = v.mh;
    const Vector2 shake = FxShake(a);
    const float s = v.s, ox = v.ox + shake.x, oy = v.oy + shake.y;

    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
    // 只畫看得到的格子
    int x0 = std::max(0, (int)std::floor((r.x - ox) / s)), x1 = std::min(mw, (int)std::ceil((r.x + r.width - ox) / s));
    int y0 = std::max(0, (int)std::floor((r.y - oy) / s)), y1 = std::min(mh, (int)std::ceil((r.y + r.height - oy) / s));
    const std::string& deco = a.set.levels[a.cur].deco;      // 空字串 = 這關沒有 deco:
    Texture2D inner = ThemeOr(theme, &ThemeTextures::wallInner, g_tex.wallInner);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            int i = y * MAP_STRIDE + x;
            float px = ox + x * s, py = oy + y * s;
            if (!g_state.seen[i]) { DrawRectangleRec({ px, py, s, s }, { 6, 8, 12, 255 }); continue; }
            if (!deco.empty() && deco[i] == '_') { DrawVoid(theme, px, py, s); continue; }
            if (inner.id != 0 && (g_state.map[i] & TILE_TYPE_MASK) == T_WALL) {
                bool surrounded = true;                     // 上下左右和四個斜角都是牆（或留白、地圖外）
                for (int ny = y - 1; ny <= y + 1 && surrounded; ny++)
                    for (int nx = x - 1; nx <= x + 1; nx++)
                        if (!IsWallAt(nx, ny, mw, mh)) { surrounded = false; break; }
                if (surrounded) { DrawTex(inner, px, py, s); continue; }
            }
            DrawTile(g_state.map[i], theme, x, y, px, py, s);
        }
    // 裝飾圖畫在所有格子上面（大張的才能壓在格子上）；左上角那格沒看過就不畫
    if (!deco.empty()) {
        const auto& cat = DecoCatalog();
        for (int y = 0; y < mh; y++)
            for (int x = 0; x < mw; x++) {
                char c = deco[y * MAP_STRIDE + x];
                if (c == '.' || c == '_' || !g_state.seen[y * MAP_STRIDE + x]) continue;
                auto it = cat.find(c);
                if (it == cat.end()) continue;
                const DecoDef& d = it->second;
                float px = ox + x * s, py = oy + y * s;
                if (px > r.x + r.width || py > r.y + r.height || px + d.w * s < r.x || py + d.h * s < r.y) continue;
                Texture2D t = DecoTexture(d.file);
                if (t.id != 0) DrawTexturePro(t, { 0, 0, (float)t.width, (float)t.height }, { px, py, d.w * s, d.h * s }, { 0, 0 }, 0, WHITE);
                else DrawDecoPlaceholder(d, px, py, s);
            }
    }
    for (int e = 0; e < g_level.nenemies; e++) {
        const Enemy& en = g_state.enemies[e];
        if (en.ealive && g_state.seen[en.ey * MAP_STRIDE + en.ex]) {
            Vector2 p = FxEnemyPos(a, e);
            DrawVirus(ox + p.x * s, oy + p.y * s, s);
        }
    }
    FxDrawWin(a, ox, oy, s);
    // 幽靈：最快那次過關、執行到同一塊時機器人在哪裡（F7 開關）
    if (a.ghostOn && !a.ghost.empty() && !a.runPath.empty()) {
        const GhostPt& g = a.ghost[std::min(a.runPath.size(), a.ghost.size()) - 1];
        DrawRobot(ox + g.x * s, oy + g.y * s, s, (g.dir & 3) * 90.0f - 90.0f, false, Fade(SKYBLUE, 0.5f));
    }
    RobotPose bot = FxRobotPose(a);
    DrawRobot(ox + bot.x * s, oy + bot.y * s, s, bot.angle, g_state.holding, FxRobotTint(a));

    // 滑鼠移到格子上：顯示格子名稱和代碼（對應 call Scan 的回傳值）
    Vector2 mp = GetMousePosition();
    int hx = (int)std::floor((mp.x - ox) / s), hy = (int)std::floor((mp.y - oy) / s);
    bool hoverMap = CheckCollisionPointRec(mp, r) && !a.mapCam.dragging &&
                    !(a.mapCam.zoom > 1.0001f && CheckCollisionPointRec(mp, FitButtonRect(r)));
    if (hoverMap && hx >= 0 && hy >= 0 && hx < mw && hy < mh && g_state.seen[hy * MAP_STRIDE + hx]) {
        int t = g_state.map[hy * MAP_STRIDE + hx] & TILE_TYPE_MASK;
        char tip[64];
        std::snprintf(tip, sizeof tip, "(%d,%d) %s = %d", hx, hy, TileName(t), t);
        DrawRectangleLinesEx({ ox + hx * s, oy + hy * s, s, s }, 2, C_YELLOW);
        int w = MeasureText(tip, FONT) + 12;
        DrawRectangle((int)r.x + 4, (int)(r.y + r.height) - 30, w, 26, Fade(BLACK, 0.75f));
        DrawText(tip, (int)r.x + 10, (int)(r.y + r.height) - 27, FONT, C_YELLOW);
    }
    EndScissorMode();

    // 放大時：右上角顯示倍率和 FIT 按鈕（雙擊地圖也可以回到整張地圖）
    if (a.mapCam.zoom > 1.0001f) {
        Rectangle fb = FitButtonRect(r);
        char z[16];
        std::snprintf(z, sizeof z, "x%.1f", s / std::floor(PanelFit(r, mw, mh)));
        int zw = MeasureText(z, FONT);
        DrawRectangle((int)fb.x - zw - 18, (int)fb.y, zw + 12, (int)fb.height, Fade(BLACK, 0.6f));
        DrawText(z, (int)fb.x - zw - 12, (int)fb.y + 5, FONT, TEXT);
        Button(fb, "FIT");
    }
    // 變體地圖 / 多組測資：右下角顯示現在是第幾張（程式要在每一張都能過關）
    int nVar = a.set.levels[a.cur].VariantCount();
    if (nVar > 1) {
        char v[48];
        std::snprintf(v, sizeof v, "%s %d/%d - must work on all", a.set.levels[a.cur].VariantWord(), a.variant + 1, nVar);
        int vw = MeasureText(v, FONT);
        int vx = (int)(r.x + r.width) - vw - 18, vy = (int)(r.y + r.height) - 32;   // 右下角（左下角是滑鼠提示）
        DrawRectangle(vx, vy, vw + 12, 26, Fade(BLACK, 0.6f));
        DrawText(v, vx + 6, vy + 5, FONT, C_YELLOW);
    }
    if (g_state.status == ST_FAULT) DrawRectangleLinesEx(r, 4, C_RED);
    else if (g_state.status == ST_WON) DrawRectangleLinesEx(r, 4, C_GREEN);
    else DrawRectangleLinesEx(r, 2, BORDER);
}

// ---------------------------------------------------------------- 暫存器面板
void DrawRegisterPanel(const App& a, Rectangle r) {
    Panel(r, "REGISTERS / FLAGS");
    const GameState* prev = a.history.empty() ? nullptr : &a.history.back();
    static const int order[8] = { R_AX, R_BX, R_CX, R_DX, R_SI, R_DI, R_BP, R_SP };
    static const char* names[8] = { "AX", "BX", "CX", "DX", "SI", "DI", "BP", "SP" };
    char buf[64];
    for (int i = 0; i < 8; i++) {
        int reg = order[i];
        float x = r.x + 14 + (i % 4) * 128, y = r.y + 36 + (i / 4) * 54;
        uint16_t v = g_state.regs[reg];
        bool changed = prev && prev->regs[reg] != v;
        DrawText(names[i], (int)x, (int)y, FONT, DIM);
        std::snprintf(buf, sizeof buf, "%04X", v);
        DrawText(buf, (int)x + 32, (int)y, FONT, changed ? C_YELLOW : TEXT);
        std::snprintf(buf, sizeof buf, "%d", (int16_t)v);
        DrawText(buf, (int)x + 32, (int)y + 22, FONT, changed ? C_YELLOW : DIM);
    }
    // 旗標（下一塊是跳躍時，它要看的旗標會閃黃框，右邊寫這一步會不會跳）
    JumpInfo jmp;
    const bool jumping = FxJumpInfo(a, jmp);
    struct { const char* n; uint16_t bit; } flags[] = { {"CF",F_CF}, {"ZF",F_ZF}, {"SF",F_SF}, {"OF",F_OF}, {"DF",F_DF} };
    for (int i = 0; i < 5; i++) {
        bool on = g_state.vflags & flags[i].bit;
        bool changed = prev && ((prev->vflags ^ g_state.vflags) & flags[i].bit);
        Rectangle b = { r.x + 14 + i * 68, r.y + 150, 58, 30 };
        DrawRectangleRec(b, on ? Color{ 40, 110, 80, 255 } : Color{ 34, 40, 56, 255 });
        const bool tested = jumping && (jmp.flagMask & flags[i].bit);
        const bool pulse = tested && std::fmod(GetTime(), 0.8) < 0.5;
        DrawRectangleLinesEx(b, tested ? 3.0f : 2.0f, tested ? (pulse ? C_ORANGE : Color{ 150, 95, 40, 255 }) : changed ? C_YELLOW : BORDER);
        std::snprintf(buf, sizeof buf, "%s %d", flags[i].n, on ? 1 : 0);
        DrawText(buf, (int)b.x + 6, (int)b.y + 5, FONT, on ? WHITE : DIM);
    }
    if (jumping) {
        DrawText(jmp.head.c_str(), (int)r.x + 362, (int)r.y + 137, 10, DIM);
        DrawText(jmp.result.c_str(), (int)r.x + 362, (int)r.y + 153, FONT, jmp.taken ? C_ORANGE : DIM);
    }
    std::snprintf(buf, sizeof buf, "IP %d   CLK %u / %d   BLOCKS %d", g_state.vip, g_state.clocks,
                  g_level.maxClocks, a.prepared ? g_blockCount : 0);
    DrawText(buf, (int)r.x + 14, (int)r.y + 194, FONT, DIM);
    if (g_level.maxClocks > 0) {
        float ratio = 1.0f - (float)g_state.clocks / (float)g_level.maxClocks;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        Rectangle bar = { r.x + 362, r.y + 198, 140, 10 };
        DrawRectangleRec(bar, BG);
        Color bc = ratio > 0.25f ? C_GREEN : ratio > 0.10f ? C_YELLOW : C_RED;
        DrawRectangle((int)bar.x, (int)bar.y, (int)(bar.width * ratio), (int)bar.height, bc);
        DrawRectangleLinesEx(bar, 1, BORDER);
    }

    // 右欄：機器人與 I/O
    float rx = r.x + 530;
    static const char* dirs[4] = { "UP", "RIGHT", "DOWN", "LEFT" };
    DrawLine((int)rx - 14, (int)r.y + 32, (int)rx - 14, (int)(r.y + r.height) - 6, BORDER);
    std::snprintf(buf, sizeof buf, "BOT (%d,%d) %s", g_state.rx, g_state.ry, dirs[g_state.rdir & 3]);
    DrawText(buf, (int)rx, (int)r.y + 36, FONT, TEXT);
    std::snprintf(buf, sizeof buf, "BITS %d", g_state.bitsGot);
    DrawText(buf, (int)rx, (int)r.y + 62, FONT, ACCENT);
    if (g_state.holding) DrawText("PACKET", (int)rx + 80, (int)r.y + 62, FONT, C_ORANGE);
    if (g_level.lflags & LF_BATTERY) {
        std::snprintf(buf, sizeof buf, "BATT %d", g_state.battery);
        DrawText(buf, (int)rx, (int)r.y + 88, FONT, g_state.battery < 5 ? C_RED : C_GREEN);
    }
    if (g_level.ninputs) {
        std::snprintf(buf, sizeof buf, "IN  %d/%d", g_state.inPos, g_level.ninputs);
        DrawText(buf, (int)rx, (int)r.y + 120, FONT, DIM);
    }
    if (g_level.noutputs) {
        std::snprintf(buf, sizeof buf, "OUT %d/%d", g_state.outPos, g_level.noutputs);
        DrawText(buf, (int)rx, (int)r.y + 146, FONT, g_state.outPos == g_level.noutputs ? C_GREEN : DIM);
    }
    if (g_level.irqEvery) {                                     // irq:：計時中斷
        if (g_state.inIrq) std::snprintf(buf, sizeof buf, "IRQ  in handler");
        else std::snprintf(buf, sizeof buf, "IRQ  in %d clk", (int)(g_state.irqNext - std::min(g_state.irqNext, g_state.clocks)));
        DrawText(buf, (int)rx, (int)r.y + 172, FONT, g_state.inIrq ? C_YELLOW : DIM);
    }
}

// ---------------------------------------------------------------- I/O 紙帶
//  IN ：讀過的變灰，下一個要讀的有黃框。
//  OUT：還沒寫的是暗的（期望值），寫對了變綠、打勾；寫錯的那一格變紅，顯示程式寫了什麼。
//  放不下時整條往左捲，讓下一格保持在畫面裡。
constexpr float TAPE_ROW = 30;

float IoTapeHeight() {
    int rows = (g_level.ninputs > 0) + (g_level.noutputs > 0) + ((g_level.goal & GOAL_MEM) && g_level.nmem > 0);
    return TAPE_ROW * rows + (rows ? 8 : 0);
}

struct TapeCell { std::string text; Color fg, bg, border; bool tick; };

static void DrawTapeRow(Rectangle r, const char* label, const std::vector<TapeCell>& cells, int focus) {
    DrawText(label, (int)r.x, (int)r.y + 5, FONT, DIM);
    const float x0 = r.x + 46, w = r.width - 46, GAP = 4;
    auto cellW = [&](const TapeCell& c) { return (float)std::max(30, MeasureText(c.text.c_str(), FONT) + 14 + (c.tick ? 16 : 0)); };
    // 捲動：focus 的右邊再留一格看得到
    float off = 0, x = 0;
    for (int i = 0; i < (int)cells.size(); i++) {
        x += cellW(cells[i]) + GAP;
        if (i <= focus + 1) off = std::fmax(0.0f, x - GAP - w);
    }
    BeginScissorMode((int)x0, (int)r.y, (int)w, (int)r.height);
    x = x0 - off;
    for (const auto& c : cells) {
        Rectangle b = { x, r.y + 1, cellW(c), r.height - 4 };
        DrawRectangleRec(b, c.bg);
        DrawRectangleLinesEx(b, 2, c.border);
        DrawText(c.text.c_str(), (int)b.x + 7, (int)b.y + 4, FONT, c.fg);
        if (c.tick) {                                       // 打勾（預設字型沒有勾的字元）
            float tx = b.x + b.width - 18, ty = b.y + 13;
            DrawLineEx({ tx, ty }, { tx + 4, ty + 5 }, 2, C_GREEN);
            DrawLineEx({ tx + 4, ty + 5 }, { tx + 12, ty - 6 }, 2, C_GREEN);
        }
        x += b.width + GAP;
    }
    EndScissorMode();
}

void DrawIoTape(Rectangle r) {
    DrawRectangleRec(r, PANEL);
    DrawRectangleLinesEx(r, 2, BORDER);
    Rectangle row = { r.x + 10, r.y + 5, r.width - 16, TAPE_ROW };
    const bool over = g_state.status >= ST_WON;
    if (g_level.ninputs) {
        std::vector<TapeCell> cells;
        for (int i = 0; i < g_level.ninputs; i++) {
            bool read = i < g_state.inPos, next = i == g_state.inPos && !over;
            cells.push_back({ std::to_string(g_level.inputs[i]), read ? Color{ 80, 90, 115, 255 } : TEXT,
                              read ? BG : PANEL_HI, next ? C_YELLOW : BORDER, false });
        }
        DrawTapeRow(row, "IN", cells, g_state.inPos);
        row.y += TAPE_ROW;
    }
    if (g_level.noutputs) {
        std::vector<TapeCell> cells;
        const bool wrong = g_state.status == ST_FAULT && g_state.fault == FAULT_WRONG_OUTPUT;
        const std::string wrote = std::to_string((int16_t)g_state.regs[R_AX]);
        const TapeCell bad = { wrote, WHITE, { 130, 34, 40, 255 }, C_RED, false };
        for (int i = 0; i < g_level.noutputs; i++) {
            if (wrong && i == g_state.outPos) { cells.push_back(bad); continue; }
            bool done = i < g_state.outPos, next = i == g_state.outPos && !over;
            cells.push_back({ std::to_string(g_level.outputs[i]), done ? C_GREEN : DIM,
                              done ? Color{ 24, 60, 48, 255 } : BG, next ? C_YELLOW : done ? Color{ 50, 130, 90, 255 } : BORDER, done });
        }
        if (wrong && g_state.outPos >= g_level.noutputs) cells.push_back(bad);      // 多寫的
        DrawTapeRow(row, "OUT", cells, g_state.outPos);
        row.y += TAPE_ROW;
    }
    if ((g_level.goal & GOAL_MEM) && g_level.nmem > 0) {   // goal: mem：記憶體裡已經對的值打勾
        std::vector<TapeCell> cells;
        int firstWrong = -1;
        for (int i = 0; i < g_level.nmem; i++) {
            int addr = g_level.memAddr + 2 * i;
            int16_t got = (int16_t)(g_state.mem[addr] | (g_state.mem[addr + 1] << 8));
            bool ok = got == g_level.memWant[i];
            if (!ok && firstWrong < 0) firstWrong = i;
            cells.push_back({ std::to_string(g_level.memWant[i]), ok ? C_GREEN : DIM,
                              ok ? Color{ 24, 60, 48, 255 } : BG, ok ? Color{ 50, 130, 90, 255 } : BORDER, ok });
        }
        DrawTapeRow(row, "MEM", cells, firstWrong < 0 ? 0 : firstWrong);
    }
}

// ---------------------------------------------------------------- 記憶體視窗
void DrawMemoryPanel(App& a, Rectangle r) {
    Panel(r, "MEMORY  (wheel to scroll)");
    const int rowH = 22, visible = (int)((r.height - 34) / rowH);
    const int totalRows = MEM_SIZE / 16;
    if (ui::Hover(r)) a.memScroll -= (int)GetMouseWheelMove() * 2;
    if (a.memScroll < 0) a.memScroll = 0;
    if (a.memScroll > totalRows - visible) a.memScroll = totalRows - visible;

    // 右上角：跳到 .data / 堆疊
    if (Button({ r.x + r.width - 150, r.y + 2, 70, 22 }, "DATA")) a.memScroll = 0;
    if (Button({ r.x + r.width - 76, r.y + 2, 70, 22 }, "STACK"))
        a.memScroll = g_state.regs[R_SP] / 16 - visible / 2;

    int sp = g_state.regs[R_SP];
    char buf[16];
    float cellW = (r.width - 70) / 16;
    for (int row = 0; row < visible; row++) {
        int addrRow = (a.memScroll + row) * 16;
        if (addrRow >= MEM_SIZE) break;
        float y = r.y + 32 + row * rowH;
        std::snprintf(buf, sizeof buf, "%04X", addrRow);
        DrawText(buf, (int)r.x + 8, (int)y, FONT, DIM);
        for (int c = 0; c < 16; c++) {
            int addr = addrRow + c;
            float x = r.x + 64 + c * cellW;
            Color col = addr < g_dataEnd ? TEXT : (addr >= sp ? ACCENT_DEFAULT : Color{ 80, 90, 115, 255 });
            bool written = g_state.lastAddr != 0xFFFF && addr >= g_state.lastAddr &&
                           addr < g_state.lastAddr + g_state.lastSize;
            if (written) DrawRectangleRec({ x - 2, y - 1, cellW - 2, rowH - 2 }, { 120, 100, 20, 255 });
            if (addr == sp && sp < MEM_SIZE) DrawRectangleLinesEx({ x - 2, y - 1, cellW * 2 - 2, rowH - 2 }, 1, ACCENT);
            std::snprintf(buf, sizeof buf, "%02X", g_state.mem[addr]);
            DrawText(buf, (int)x, (int)y, FONT, written ? WHITE : col);
        }
    }
    // 滑鼠在 .data 變數上：顯示變數名稱
    Vector2 mp = GetMousePosition();
    if (mp.x > r.x + 64 && mp.y > r.y + 32 && ui::Hover(r)) {
        int c = (int)((mp.x - r.x - 64) / cellW), row = (int)((mp.y - r.y - 32) / rowH);
        int addr = (a.memScroll + row) * 16 + c;
        for (const auto& d : a.prog.data) {
            int start = d.decl.vaddr, end = start + d.decl.vcount * d.decl.vsize;
            if (a.prepared && addr >= start && addr < end && c < 16) {
                std::snprintf(buf, sizeof buf, "@%04X", start);
                std::string tip = d.name + " " + buf;
                int w = MeasureText(tip.c_str(), FONT) + 12;
                DrawRectangle((int)mp.x + 12, (int)mp.y - 28, w, 26, Fade(BLACK, 0.8f));
                DrawText(tip.c_str(), (int)mp.x + 18, (int)mp.y - 25, FONT, C_YELLOW);
            }
        }
    }
}