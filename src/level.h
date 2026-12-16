// =============================================================================
//  level.h — 讀關卡檔、檢查這關能用哪些指令、存讀進度
//  關卡檔格式見 levels/README.md
// =============================================================================
#pragma once
#include "shared.h"
#include "program.h"
#include <string>
#include <vector>
#include <set>
#include <map>

// 系列：levels/series.txt 的一段（docs/系列分支計畫.md）
struct SeriesInfo {
    std::string id;                     // main、user、dev、earth…（英文小寫，也是資料夾名稱）
    std::string title;                  // 畫面上的名稱
    std::string intro, ending;          // 第一次進入 / 全部破完的台詞（之後的過場用）
    unsigned color = 0x4FD1FF;          // 系列主色 0xRRGGBB
    std::vector<std::string> after;     // 要先破完哪些系列（指令也從這些系列繼承）
    bool hidden = false;                // 還沒開放前完全不顯示
    std::vector<int> levels;            // 這個系列的關卡（LevelSet::levels 的 index，照順序：主幹、line 1、line 2…）
    std::vector<std::string> lines;     // 支線名稱（series.txt 的 line: <名稱> <關卡…>），lines[0] = 主幹
    char letter = 'M';                  // 顯示編號的字母：M0、U1、D2…
};

// 裝飾圖（assets/deco/deco.txt）：關卡檔 deco: 裡的一個字元 = 一張圖的左上角，蓋住 w × h 格
struct DecoDef {
    char ch = 0;
    std::string file;                   // assets/deco/ 底下的路徑，例如 main/chip.png
    int w = 1, h = 1;
    std::string note;                   // 說明（給人看的）
};
// 讀 assets/deco/deco.txt（只讀一次）。檔案不存在 = 沒有任何裝飾（deco: 只能用 . 和 _）
const std::map<char, DecoDef>& DecoCatalog();
const std::string& DecoCatalogError();  // deco.txt 格式錯誤（空字串 = 沒問題）

// badge:（挑戰徽章，三顆星以外的額外目標）：
//   badge: blocks <n> <名稱>     積木數 <= n
//   badge: clocks <n> <名稱>     時脈數 <= n（每張地圖 / 每組測資都要）
//   badge: without <項目> <名稱>  不用某個指令 / 程序（寫法跟 new:、ban: 一樣）
struct Badge {
    std::string kind;                   // blocks、clocks、without
    int n = 0;
    std::string item;                   // without 的項目
    std::string name;                   // 顯示的名稱
};

struct LevelInfo {
    std::string id;                     // <系列>/<名稱>，例如 dev/adder
    std::string code;                   // 顯示用編號：主幹 M0、M1…，系列 U1、D1、E1…
    int series = 0;                     // LevelSet::series 的 index
    int inSeries = 0;                   // 系列裡第幾關（0 起算）
    int line = 0;                       // 支線：0 = 系列的主幹（levels:），1、2… = series.txt 的第幾個 line:
    int prev = -1;                      // 前一關（同一條線的前一關；支線第一關 = 主幹最後一關；系列第一關 = -1）
    std::string file;
    std::string title, text, log;   // log:系統日誌（劇情，只在關卡簡報顯示）
    std::vector<std::string> hints;
    std::vector<std::string> newItems;  // 這關新開放的指令（顯示用）
    std::vector<std::string> banned;    // ban:：這關「故障」不能用的指令 / 機器人程序（只影響這一關，不會往後傳）
    std::set<int> allowedOps;           // 這關能用的 opcode（主幹 + 同系列前面 + 這關，見 series.txt）
    std::set<int> allowedBuiltins;      // 開放的 call 機器人程序
    bool allowData = false;             // 可以用 .data
    bool allowProc = false;             // 可以自己寫 PROC 再 call
    int maxBlocks = 0;                  // 積木數硬上限（0 = 沒有）
    std::vector<Badge> badges;          // badge:
    bool custom = false;                // levels/custom/ 的自訂關卡（不在世界地圖上、不算總星數、所有指令都能用）
    // lock: random <op> <n> ...：每次執行抽一個鎖值，密碼 = 鎖值依序套用這些運算
    bool lockRandom = false;
    std::vector<std::pair<std::string, int>> lockOps;
    LevelDef def{};
    // deco:（只影響畫面，組語核心不知道）：位址跟 lmap 一樣 = y * MAP_STRIDE + x。
    // '.' = 沒有裝飾、'_' = 留白（畫背景）、其他字元 = 裝飾圖的左上角（DecoCatalog）。沒寫 deco: 就是空字串
    std::string deco;
    // code:（一行一個 code:）：玩家第一次進關卡、還沒有存檔時，程式區先放這段。空字串 = 用預設的空程式
    std::string starter;
    // variant:：同一關的其他地圖。variants[0] 就是 map:，有 variant: 時每張都是一份完整的 LevelDef。
    // 遊戲進關卡時隨機挑一張；過關時要所有地圖都過才算。CoreTest 每一張都跑。沒寫 variant: 就是空的
    // variant: 底下沒有地圖列 = 地圖跟 map: 一樣，只換 vinput: / voutput:（一組新的測資）
    std::vector<LevelDef> variants;
    bool variantsSameMap = false;       // 每個 variant: 都沒有地圖列（只換測資）：畫面寫 Input 2/3，不寫 Map 2/3
    int VariantCount() const { return variants.empty() ? 1 : (int)variants.size(); }
    const char* VariantWord() const { return variantsSameMap ? "Input" : "Map"; }
};

struct LevelSet {
    std::vector<SeriesInfo> series;     // 照 series.txt 的順序
    std::vector<LevelInfo> levels;      // 所有關卡：照系列、再照系列裡的順序
    // 用關卡 id（dev/adder）或顯示編號（D2，不分大小寫）找關卡；找不到回傳 -1
    int Find(const std::string& idOrCode) const;
    // 下一關：同系列的下一關；系列最後一關回傳 -1
    int Next(int index) const;
    const struct WorldMap* map = nullptr;   // 世界地圖（levels/map.txt）；有的話解鎖看地圖連線
    std::vector<std::string> customErrors;  // levels/custom/ 讀不進來的檔案（不影響其他關卡）
    int StoryCount() const;             // 不算自訂關卡的關卡數
};

bool LoadLevelFile(const std::string& path, LevelInfo& out, std::string& err);
int MapCharTile(char c);                // 地圖字元 → 格子代碼（-1 = 不認得；關卡編輯器用）

// 關卡檔的原文（CoreTest --check 的玩法不變檢查用）：地圖區塊照原樣，其他欄位一行一個
struct LevelText {
    std::vector<std::string> map, params, deco;                 // map: / params: / deco: 區塊的每一行
    std::vector<std::pair<std::string, std::string>> fields;    // 其他欄位：key（小寫）、值（去掉行尾註解）
    std::vector<int> fieldLines;                                // 每個欄位在第幾行
};
bool ReadLevelText(const std::string& path, LevelText& out, std::string& err);
// 讀 dir/series.txt 和清單裡每個關卡檔（dir/<系列>/<名稱>.txt），算出每關能用的指令。
// 錯誤（清單寫錯、檔案不存在、after: 循環…）放進 err
bool LoadAllLevels(const std::string& dir, LevelSet& out, std::string& err);
// lockRandom 的關卡：用 seed 抽 d.lockValue，再算出 d.unlockKey（其他關卡不動）
void RollLock(const LevelInfo& lv, LevelDef& d, uint32_t seed);
// variant: 的關卡：把第 k 張地圖（0 = map:）放進 d（地圖、大小、起點、病毒、輸入、輸出）；其他關卡不動
void ApplyVariant(const LevelInfo& lv, LevelDef& d, int k);
// 這關能不能用某個指令 / 機器人程序 / data / PROC（名稱跟 new: 的寫法一樣，不分大小寫）
bool IsAllowedIn(const LevelInfo& lv, const std::string& name);
// 這個名稱是不是被這關的 ban: 禁用（別名也算，例如 ban: je 也禁 jz）
bool IsBannedIn(const LevelInfo& lv, const std::string& name);
// 檢查程式有沒有用到這關還沒開放的東西；回傳空字串 = 沒問題。errorBlock 指出哪一塊
std::string CheckAllowed(const LevelInfo& lv, const Program& p, int& errorBlock);

// ---------------------------------------------------------------- 進度
// saves/progress.txt：一行一關 <關卡 id> <星星> <最少積木> <最少時脈>，
// 另外 seen <系列 id>（看過的系列過場）、at <x> <y>（世界地圖上 CodeBot 的位置）
struct LevelRecord { int stars = 0; int bestBlocks = 0; int bestClocks = 0; };
struct Progress {
    std::map<std::string, LevelRecord> rec;   // key = 關卡 id
    std::map<std::string, int> badges;  // badge <關卡 id> <bitmask>：拿到的徽章（第 k 個 badge: = bit k）
    std::set<int> daily;                // daily <yyyymmdd>：完成每日挑戰的日子
    int dailyDate = 0;                  // dailypick <yyyymmdd> <關卡 id>：今天抽到哪一關（同一天不會換）
    std::string dailyId;
    std::set<std::string> seen;
    int atX = -1, atY = -1;
    bool unlockAll = false;             // F12 開發用（不存檔）
    int Stars(const std::string& id) const { auto it = rec.find(id); return it == rec.end() ? 0 : it->second.stars; }
};
// 讀進度；遇到舊格式（第一欄是 0–15 的關卡編號）會換成新的 id，舊的 saves/levelNN.asm 也搬到新路徑
// （舊檔留一份 progress.old.txt）。note = 給人看的轉換訊息（沒有轉換就是空的）
// write = false：只讀不寫（截圖模式），舊格式照樣換成新 id，但不搬檔、不改存檔
bool LoadProgress(const std::string& path, const LevelSet& set, Progress& out, std::string* note = nullptr, bool write = true);
// 舊的關卡編號 0–15 → 新的關卡 id（找不到回傳空字串）
std::string OldLevelId(int number);
bool SaveProgress(const std::string& path, const Progress& p);
// 能不能玩：有世界地圖（set.map）就看地圖連線（mapdata.cpp）——起點和跟起點相連的關卡一開始就開放，
// 其他關卡 = 銅線連到一個破了的關卡（中間可以經過開放的分歧點和門）。
// 沒有地圖時（只讀關卡的工具）：同系列照順序，系列第一關 = after: 的系列全部破完
bool IsUnlocked(const Progress& p, const LevelSet& set, int index);
bool IsUnlockedOnMap(const struct WorldMap& m, const LevelSet& set, const Progress& p, int level);
bool SeriesCleared(const Progress& p, const LevelSet& set, int series);
int  TotalStars(const Progress& p, const LevelSet& set);   // 只算清單裡還有的關卡
// 過關時更新紀錄（星星、積木數、時脈數各自取最好）
void RecordWin(Progress& p, const std::string& id, int stars, int blocks, int clocks);

// ---------------------------------------------------------------- 重玩（徽章、成績碼、每日挑戰）
// 程式原文有沒有用到某一項（照字看：指令 / call 的程序名稱、data = 有 .data、PROC = 自己寫了程序、index = 有 []）
bool ProgramTextUses(const std::string& text, const std::string& item);
// 這次過關拿到哪些徽章（bitmask）；clocks = 每張地圖裡最慢的那張
int EarnedBadges(const LevelInfo& lv, const std::string& programText, int blocks, int clocks);
std::string BadgeRule(const Badge& b);  // 例如 "blocks <= 9"、"no LOOP"
// 成績碼：ASM1:<關卡 id>:<積木>:<時脈>:<星星>:<徽章>:<檢查碼>，給離線班級排行榜用
std::string MakeScoreCode(const std::string& id, int blocks, int clocks, int stars, int badges);
struct ScoreEntry { std::string name, id; int blocks = 0, clocks = 0, stars = 0, badges = 0; };
bool ParseScoreCode(const std::string& code, ScoreEntry& out);   // 格式或檢查碼不對 = false
// 讀班級成績檔（一行 <名字> <成績碼>，# 開頭是註解）；壞掉的行數放進 bad
std::vector<ScoreEntry> LoadClassScores(const std::string& path, int* bad = nullptr);
// 每日挑戰：今天（yyyymmdd）從破過的關卡挑一關；沒有破過任何關卡 = -1
int DailyLevel(const LevelSet& set, const Progress& p, int today);
int TodayDate();                        // 本機日期 yyyymmdd
int DailyStreak(const Progress& p, int today);   // 連續幾天完成（今天還沒做就從昨天算）

// 剛停下來的錯誤跟輸出有關時的一行說明（照 g_state / g_level 算，遊戲和 CoreTest 共用），其他錯誤回傳空字串：
//   Wrong Output → "Output #2: wrote 17, expected 18"；Goal Not Met 但數字沒寫完 → "Wrote 3 of 4 numbers"
std::string OutputFaultDetail();

// 玩家的程式存在 saves/<關卡 id>.asm，參考解答在 solutions/<關卡 id>.asm
std::string SavePath(const LevelInfo& lv);
std::string SolutionPath(const LevelInfo& lv);
