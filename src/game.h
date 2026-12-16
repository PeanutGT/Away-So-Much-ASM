// =============================================================================
//  game.h — 遊戲本體（raylib）的共用狀態與各模組的入口
//
//    main.cpp    主迴圈、畫面切換、Run / Step / Step Back / Reset 的控制邏輯
//    render.cpp  地圖、暫存器面板、記憶體面板（DrawMap / DrawPanels）
//    editor.cpp  程式區：文字編輯器、中斷點、執行位置；之後可以加拖曳積木（BlockEditor）
//    briefing.cpp  進關卡時的關卡簡報
//    skilltree.cpp 技能樹（所有指令排成一棵樹，學過的點亮）
//    cutscene.cpp  過場：系列標題（intro:）、系列破關（ending:）、開場
//    effects.cpp   補間移動、音效、出錯和過關演出
//    ui.h        按鈕、面板、配色
//
//  注意：raylib.h 不能跟 windows.h 一起 include。
// =============================================================================
#pragma once
#include "shared.h"
#include "program.h"
#include "level.h"
#include "reference.h"
#include "worldmap.h"
#include "raylib.h"
#include "lang.h"
#include <string>
#include <vector>
#include <deque>

constexpr const char* PROGRESS_PATH = "saves/progress.txt";
constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 800;

// 關卡畫面的配置（左上地圖、右上程式、左下暫存器、右下記憶體、最下面按鈕）
constexpr Rectangle RECT_TOPBAR   = {   0,   0, 1280,  44 };
constexpr Rectangle RECT_MAP      = {  16,  52,  704, 440 };
constexpr Rectangle RECT_PROGRAM  = { 736,  52,  528, 440 };
constexpr Rectangle RECT_REGS     = {  16, 504,  704, 228 };
constexpr Rectangle RECT_MEMORY   = { 736, 504,  528, 228 };
constexpr Rectangle RECT_CONTROLS = {  16, 742, 1248,  46 };

enum class Screen { Title, LevelSelect, Level, Ending, Editor };

// 關卡畫面地圖面板的鏡頭（render.cpp）：滾輪縮放、拖曳平移、跟著機器人
struct MapCamera {
    float zoom = 1;                     // 1 = 剛好放下整張地圖
    float camX = 0, camY = 0;           // 面板中心對到地圖的哪裡（格子座標，可以有小數）
    bool  follow = true;                // 機器人跑出畫面中間 70% 就跟過去；手動拖曳後關掉
    bool  chasing = false;              // 正在跟過去（跟到機器人在中間附近才停）
    bool  centered = false;             // camX / camY 已經設定過（進關卡後第一次畫時置中）
    int   dragButton = -1;              // 按住的滑鼠鍵（還沒按 = -1）
    bool  dragging = false;             // 已經在拖曳（左鍵要移動超過 4 px 才算）
    Vector2 pressPos{}, lastPos{};
    double lastClick = -10;             // 上一次在地圖上點左鍵的時間（雙擊判定）
};

// Tab 自動補全（complete.cpp）
struct CompItem {
    std::string text;                   // 補完後的字
    std::string desc;                   // 右邊的一行說明
    bool isNew = false;                 // 這關 new: 開放的
    bool space = false;                 // 補完後自動加一個空白（有運算元的指令）
};
struct Completion {
    bool open = false;
    std::vector<CompItem> items;
    int sel = 0, scroll = 0;
    int line = -1, startCol = 0, endCol = 0;   // 正在補的字在哪一行、從第幾欄到第幾欄
    Rectangle rect{};                   // 上一幀畫的位置（程式區的滑鼠點擊要避開）
};

// 過場（cutscene.cpp）：黑畫面中央一個字一個字打出標題，下面幾行台詞。
// 開著時蓋住整個畫面、鍵盤滑鼠都交給它，關掉後底下的畫面照常（關卡簡報、選關…）
struct Cutscene {
    bool open = false;
    std::string label;                  // 標題上面的小字（例如 SERIES CLEAR），可以是空的
    std::string title;                  // 打字效果的大標題
    std::vector<std::string> lines;     // 標題下面的台詞（自動換行）
    Color color{};                      // 標題的顏色（系列主色）
    float t = 0;                        // 已經播了幾秒
    bool still = false;                 // 截圖模式：停在全部打完的樣子，不會自己關掉
};

// 補間移動、出錯和過關演出（effects.cpp）。只影響畫面和聲音，Reset / Step Back 就整個清掉
struct TrailPoint { float x, y; bool jump; };   // jump = 從上一點傳送過來的（中間不畫線）
// 資料流動畫：ReadInt（紙帶 → AX）、WriteInt（AX → 紙帶）、PUSH（暫存器 → 堆疊）、POP（堆疊 → 暫存器）
enum { FLOW_NONE, FLOW_READ, FLOW_WRITE, FLOW_PUSH, FLOW_POP };
struct Flow {
    int kind = FLOW_NONE;
    int reg = R_AX;                     // 哪個暫存器（R_*）
    std::string text;                   // 飛的那個數字
    float t = 0;
};
// 下一塊如果是跳躍：這一步會不會跳、看哪幾個旗標（暫存器面板把它們框起來）
struct JumpInfo {
    bool taken = false;
    uint16_t flagMask = 0;              // 要看的旗標（F_*）
    bool usesCx = false;                // LOOP 系列看 CX
    std::string head, result;           // 例如 "JE  (ZF = 1 ?)" / "-> jump"
};
struct Fx {
    Flow flow;
    float t = 0, dur = 0;               // 這一步的動畫播到第幾秒、總共幾秒（dur = 0：直接在定位）
    float fromX = 0, fromY = 0;         // 從哪一格、哪個方向過來
    int   fromDir = 0;
    Enemy fromEnemy[MAX_ENEMIES]{};
    float endT = -1;                    // 停下來（過關或出錯）之後過了幾秒；-1 = 還沒停
    bool  skip = false;                 // 按了 Enter / Esc / 滑鼠：下一幀直接跳到結算視窗
    std::vector<TrailPoint> trail;      // 過關：走過的路線
    float trailLen = 0;                 // 路線總長（格）
    int   starsPlayed = 0;              // 結算視窗已經響過幾顆星星
};

// 幽靈回放：每執行一塊記一次機器人的位置和方向
struct GhostPt { int16_t x, y; uint8_t dir; };

// 編輯器的 undo 快照
struct EditSnap {
    std::vector<std::string> src;
    std::vector<char> brk;
    int line = 0, col = 0;
};

// 關卡編輯器（leveledit.cpp）：畫地圖、填說明和測資，存成 levels/custom/<名稱>.txt
struct LevelEditor {
    std::string path;                       // levels/custom/<名稱>.txt；空 = 新關卡還沒存過
    std::vector<std::string> rows;          // 地圖，一格一個字元
    std::vector<std::string> keep;          // 編輯器不管的單行欄位（hint、badge、log…），原樣寫回
    std::vector<std::string> tail;          // params: / variant: 區塊，原樣接在地圖後面
    std::string title, text, input, output, starBlocks, starClocks;
    int goal = GOAL_AT_EXIT, dir = 1;       // GOAL_* 位元；機器人朝向（DIR_*）
    char brush = '#';
    int focus = -1;                         // 正在打字的欄位
    bool dirty = false, testing = false;    // testing：從編輯器進去試玩，離開關卡回編輯器
    std::string msg; bool msgErr = false;
};

struct App {
    Screen screen = Screen::Title;
    LevelSet set;                       // levels/series.txt：系列和所有關卡
    WorldMap world;                     // levels/map.txt（set.map 指到這裡）
    MapView view;                       // 世界地圖畫面：CodeBot 的位置、鏡頭、動畫
    Reference ref;                      // levels/reference.txt（關卡簡報的指令說明和範例）
    std::string refError;               // 讀不到就留著錯誤訊息，簡報裡顯示，遊戲照常玩
    SkillTree tree;                     // levels/skilltree.txt（技能樹的排法）
    std::string treeError;
    Progress progress;
    std::string fatal;                  // 啟動就失敗（契約不一致、關卡檔壞掉）
    bool noSave = false;                // 截圖模式：過關不寫存檔

    // ---- 目前關卡 ----
    int cur = 0;                        // set.levels 的 index
    int variant = 0;                    // variant: 的關卡：現在顯示第幾張地圖（0 = map:）
    std::string progressNote;           // 舊進度轉換成新格式時的訊息（顯示在選關畫面）
    Program prog;
    std::string progSource;             // 程式是從哪個檔案讀的（顯示用）
    bool prepared = false;              // 已經組譯成功並 Reset
    bool running = false;               // Run 中
    int  speed = 0;                     // 0–3 → 1x 2x 4x 8x
    float stepTimer = 0;
    bool skipBreakpointOnce = false;    // 從中斷點按 Run 時，第一步不要又停住
    std::deque<GameState> history;      // Step Back 用：每一步執行前的整個 GameState（滿了丟最舊的，所以用 deque）
    int hintsShown = 0;
    bool showResult = false;
    MapCamera mapCam;                   // 地圖面板的鏡頭（進關卡、Reset 時回到整張地圖）
    bool showHints = false;             // 提示書視窗（Hint 按鈕 / F1）
    bool showBrief = false;             // 關卡簡報（進關卡時自動打開、Intro 按鈕）
    int briefSel = 0;                   // 簡報裡選中第幾個新指令
    // ---- 技能樹（skilltree.cpp）：選關畫面和關卡畫面都能打開（F2）----
    bool showSkills = false;
    bool skillFromLevel = false;        // 從關卡打開：點亮 = 這關能用
    bool skillDetail = false;           // 選中指令的完整說明和範例
    std::string skillSel;               // 選中的指令名稱
    float skillScroll = 0;
    int skillTab = 0;                   // 上方分頁：0 = 指令（樹）、1 暫存器、2 旗標、3 語法、4 格子
    std::string docSel;                 // 分頁 1–4 選中的條目名稱
    // ---- 選關畫面的側邊欄（左上角三條槓）----
    bool sideMenu = false;
    float sideMenuT = 0;                // 0 = 收起來、1 = 完全拉出（動畫用）
    std::string message;                // 控制列右邊的訊息
    bool messageError = false;
    int progScroll = 0;                 // 程式區捲到第幾行
    int memScroll = 0;                  // 記憶體視窗捲到第幾列

    // ---- 程式編輯器（editor.cpp）----
    // src 是唯一的「正本」：每次修改後重新切成 prog（ReparseProgram），執行前再 BuildProgram。
    std::vector<std::string> src;       // 程式原始碼，一行一個字串
    std::vector<char> srcBreak;         // 每一行有沒有中斷點（跟著 src 一起插入 / 刪除）
    int curLine = 0, curCol = 0;        // 游標（curCol 是 byte 位置，會停在 UTF-8 字元的邊界）
    int goalCol = 0;                    // 上下移動時想回到的欄
    bool dirty = false;                 // 改過還沒存檔
    double editTime = 0;                // 最後一次修改或移動游標的時間（自動存檔、游標閃爍）
    bool scrollToCursor = false;
    std::vector<EditSnap> undo, redo;
    int lastEdit = 0, lastEditLine = -1;  // 連續打字合併成一次 undo
    int editSerial = 0;                 // 每修改一次 +1（補全用來分辨「剛打字」和「只是移動游標」）
    Completion comp;
    Cutscene cut;
    Fx fx;
    float fxFreeze = -1;                // 截圖模式 --fx：演出停在第幾秒（-1 = 沒有用）
    int   tutorialStep = -1;            // tutorial 5-step guided overlay (-1 = off)
    int   failCount = 0;                // stuck reminder: total failures in current level
    int   lastFault = 0;                // stuck reminder: last fault code
    int   sameFaultCount = 0;           // stuck reminder: consecutive identical faults
    // ---- 重玩（main.cpp）----
    std::vector<GhostPt> runPath;       // 這次執行：每一塊之後機器人在哪裡（Step Back 會拿掉最後一個）
    std::vector<GhostPt> ghost;         // 最快那次過關的路線（saves/<id>.ghost<地圖>），跟著同一塊畫半透明的機器人
    int  ghostClocks = 0;               // 幽靈那次用了幾個時脈
    bool ghostOn = true;                // F7 開關
    int  lastBadges = 0;                // 剛過關拿到的徽章（bitmask）
    bool dailyJustDone = false;         // 剛完成今天的每日挑戰
    std::string scoreCode;              // 剛過關的成績碼（結算視窗的 Copy Code）
    LevelEditor edit;                   // 關卡編輯器
    bool showCustom = false;            // 選關畫面：自訂關卡清單（levels/custom/）
};

// main.cpp
void SetMessage(App& a, const std::string& msg, bool error = false);
void EnterLevel(App& a, int index);
void OpenLevelEditor(App& a, int index);      // index = 自訂關卡；-1 = 新關卡
void DrawLevelEditor(App& a);
int SaveLevelEditor(App& a);                  // 存檔並重讀關卡；回傳這一關的 index（讀不進來 = -1）
void DrawEditorCell(char c, int dir, int gx, int gy, float x, float y, float s);   // render.cpp
bool PrepareProgram(App& a);            // Build + CheckAllowed + Upload(Core_Assemble) + Core_Reset
void StepOnce(App& a);
void StepBack(App& a);
void ResetRun(App& a);
void ProgramChanged(App& a);            // 程式被改了：停止執行、地圖回到初始狀態
void SaveAppProgress(App& a);           
// 今天的每日挑戰關卡（第一次問的時候抽，記在存檔）；還沒破過任何關卡 = -1
int  TodayDailyLevel(App& a);           // 寫 saves/progress.txt（截圖模式 noSave 時不寫）

// render.cpp
void DrawMapPanel(App& a, Rectangle r);        // 也負責鏡頭跟著機器人
void UpdateMapCamera(App& a, Rectangle r);     // 滑鼠：滾輪縮放、拖曳、雙擊 / FIT 回到整張地圖
void ResetMapCamera(App& a);                   // 回到整張地圖、打開跟隨
void ZoomMapOnRobot(App& a, float zoom);       // 以機器人為中心放大（截圖模式 --zoom）
void DrawRegisterPanel(const App& a, Rectangle r);
void DrawMemoryPanel(App& a, Rectangle r);
float IoTapeHeight();                          // I/O 紙帶要多高（這關沒有輸入也沒有輸出 = 0）
void DrawIoTape(Rectangle r);                  // I/O 紙帶：input / output 各一條

// editor.cpp
void SetProgramText(App& a, const std::string& text, bool undoable = false);  // 換掉整個程式（讀檔、F8）
void ReparseProgram(App& a);            // src → prog：重新切積木、套上中斷點
void EditorKeyboard(App& a);            // 每幀：打字、方向鍵、Ctrl 快捷鍵
void EditorTypeScript(App& a, const std::string& keys);  // 截圖模式用：模擬打字（\n = Enter，\b = Backspace）
void SaveProgram(App& a);               // 寫 saves/<系列>/<名稱>.asm
void SaveIfDirty(App& a);
void EditorAutosave(App& a);            // 停止打字 2 秒後自動存檔
void ProgramPanel(App& a, Rectangle r);
void DrawAsmLine(const std::string& s, float x, float y);   // 一行組語，用編輯器的顏色畫

bool EditorLastEditWasTyping(const App& a);   // 最後一次修改是打字或 Backspace
void EditorReplace(App& a, int line, int fromCol, int toCol, const std::string& text);   // 一步復原
bool EditorCaret(Vector2& pos);         // 上一幀游標畫在哪裡（看不到時回傳 false）
// complete.cpp
bool CompletionKeyboard(App& a);        // 清單開著時接手 Tab / ↑↓ / Esc / Enter；回傳 true = 方向鍵和 Tab 被用掉了
void CompletionAfterInput(App& a, int serialBefore, int lineBefore, int colBefore);  // 打字後更新、移動後關掉
void DrawCompletion(App& a);
bool CompletionAcceptSelected(App& a);  // 截圖模式的 \t：清單開著就補完（跟按 Tab 一樣）            // 畫清單（蓋在所有面板上面）、處理滑鼠
// effects.cpp
enum { SFX_STEP, SFX_TURN, SFX_PICK, SFX_DROP, SFX_READ, SFX_WRITE, SFX_GATE, SFX_PORTAL, SFX_ERROR, SFX_WIN, SFX_STAR, SFX_COUNT };
struct RobotPose { float x, y, angle; };       // 格子座標（可以有小數）、角度（朝右 = 0，順時針）
void FxInitAudio();
void FxCloseAudio();
void FxPlay(int sfx);
bool FxSoundOn();
void FxToggleSound(App& a);             // F3 / 側邊欄，記在 saves/settings.txt
void FxReset(App& a);
void FxStep(App& a, const GameState& prev, bool animate, float sec, float elapsed);   // Core_Step 之後：開始補間、放音效
void FxFinish(App& a);                  // 過關或出錯：開始演出
void FxUpdate(App& a);                  // 每一幀開頭
bool FxDone(const App& a);              // 演出播完了，可以跳出結算視窗
void FxSkip(App& a);
RobotPose FxRobotPose(const App& a);
Vector2 FxEnemyPos(const App& a, int i);
float FxStarScale(const App& a, int i);
Vector2 FxShake(const App& a);          // 出錯時畫面震動的位移（像素）
Color FxRobotTint(const App& a);
bool FxJumpInfo(const App& a, JumpInfo& out);        // 下一塊是跳躍時回傳 true
void FxDrawFlow(const App& a, Rectangle regs, Rectangle tape, Rectangle mem);   // 資料流動畫（畫在所有面板上面）
void FxMusic(int series);               // 每一幀：播這個系列的配樂（-1 = 不播）；F3 關音效也會關掉配樂
void FxDrawWin(const App& a, float ox, float oy, float s);
// briefing.cpp
void OpenBriefing(App& a);              // 關卡簡報：任務說明 + 這關新開放的指令和範例
void DrawBriefing(App& a);              // 畫簡報並處理它的按鍵（開著時鍵盤交給它）
void DrawRefEntry(const RefEntry& e, int x, int y, int w, int bottom);   // 一個指令的用法、說明、範例（技能樹也用）
// cutscene.cpp
void OpenSeriesIntro(App& a, int series);     // 系列標題過場（沒有 intro: 的系列不顯示），記 seen 並存檔；世界地圖的 I 鍵重看也用這個
bool MaybeSeriesIntro(App& a, int series);    // 第一次進這個系列（seen 沒有它）才打開；回傳有沒有打開
void OpenSeriesEnding(App& a, int series);    // 系列全部破完才顯示 ending:（沒破完或沒寫 ending: 就不做事）
bool MaybeOpening(App& a);
bool MaybeMidSeriesCutscene(App& a, int levelIndex);                    // 新存檔第一次開始遊戲：開場台詞，記 seen opening
bool OpenCutsceneShot(App& a, const std::string& what);   // 截圖模式的 opening / series:<id> / ending:<id>；不是這幾種回傳 false
void UpdateCutscene(App& a);                  // 按任意鍵或點滑鼠跳過
void DrawCutscene(App& a);                    // 畫過場、計時，播完自己關掉
// skilltree.cpp
void OpenSkillTree(App& a, bool fromLevel);
void OpenSkillTreeAt(App& a, const std::string& word);  // Ctrl+F2：直接打開這個字的說明（指令、暫存器、旗標…）
void DrawSkillTree(App& a);             // 畫技能樹並處理它的按鍵（開著時鍵盤交給它）
