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

constexpr int LEVEL_COUNT = 16;        // 第 0 關（教學）+ 第 1–15 關

struct LevelInfo {
    int number = 0;                     // 0–15（0 = 教學關）；levels[i].number == i
    std::string file;
    std::string title, text;
    std::vector<std::string> hints;
    std::vector<std::string> newItems;  // 這關新開放的指令（顯示用）
    std::set<int> allowedOps;           // 累積到這關為止開放的 opcode
    std::set<int> allowedBuiltins;      // 開放的 call 機器人程序
    bool allowData = false;             // 可以用 .data
    bool allowProc = false;             // 可以自己寫 PROC 再 call
    int maxBlocks = 0;                  // 積木數硬上限（0 = 沒有）
    // lock: random <op> <n> ...：每次執行抽一個鎖值，密碼 = 鎖值依序套用這些運算
    bool lockRandom = false;
    std::vector<std::pair<std::string, int>> lockOps;
    LevelDef def{};
};

bool LoadLevelFile(const std::string& path, LevelInfo& out, std::string& err);
// 讀 dir/level00.txt … level10.txt；allowed 會從第 0 關一路累積
bool LoadAllLevels(const std::string& dir, std::vector<LevelInfo>& out, std::string& err);
// lockRandom 的關卡：用 seed 抽 d.lockValue，再算出 d.unlockKey（其他關卡不動）
void RollLock(const LevelInfo& lv, LevelDef& d, uint32_t seed);
// 這關能不能用某個指令 / 機器人程序 / data / PROC（名稱跟 new: 的寫法一樣，不分大小寫）
bool IsAllowedIn(const LevelInfo& lv, const std::string& name);
// 檢查程式有沒有用到這關還沒開放的東西；回傳空字串 = 沒問題。errorBlock 指出哪一塊
std::string CheckAllowed(const LevelInfo& lv, const Program& p, int& errorBlock);

// ---------------------------------------------------------------- 進度
struct LevelRecord { int stars = 0; int bestBlocks = 0; int bestClocks = 0; };
struct Progress {
    LevelRecord rec[LEVEL_COUNT];
    bool unlockAll = false;             // F12 開發用（不存檔）
};
bool LoadProgress(const std::string& path, Progress& out);
bool SaveProgress(const std::string& path, const Progress& p);
bool IsUnlocked(const Progress& p, int index);      // index 0–15；第 0、1 關一開始就開放（教學關可以跳過）
int  TotalStars(const Progress& p);
// 過關時更新紀錄（星星、積木數、時脈數各自取最好）
void RecordWin(Progress& p, int index, int stars, int blocks, int clocks);

// 每關的程式存在 saves/levelNN.asm，解答在 solutions/levelNN.asm（NN = 關卡編號）（NN = 關卡編號）
std::string SavePath(int number);
std::string SolutionPath(int number);
