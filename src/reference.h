// =============================================================================
//  reference.h — 指令說明資料（levels/reference.txt）
//
//  進關卡時的「關卡簡報」用它顯示這關新開放的指令和範例；
//  之後的指令百科、Tab 自動補全（docs/編輯器輔助計畫.md）也讀同一份資料。
//  格式見 levels/README.md 的「指令說明 reference.txt」。不依賴 raylib，CoreTest 也能用。
// =============================================================================
#pragma once
#include <map>
#include <string>
#include <vector>

struct RefEntry {
    std::string name;                   // 顯示用名稱，照 [ ] 裡寫的（loop、Forward、.data、PROC）
    std::string kind;                   // op / call / syntax
    std::string syntax;                 // 一行用法：loop label
    std::string brief;                  // short:，40 個字元內的一行說明
    std::vector<std::string> text;      // 每個 text: 是一段
    std::vector<std::string> example;   // 每個 example: 是一行程式（保留縮排）
    std::vector<std::string> see;
    std::string alias;                  // 同義指令：[jz] alias: je
    int line = 0;                       // [名稱] 在檔案的第幾行（錯誤訊息用）
};

struct Reference {
    std::map<std::string, RefEntry> entries;    // key = 小寫、去掉開頭的 '.'
    // 不分大小寫找條目（.data 和 data 一樣），alias 會跟過去；找不到回傳 nullptr
    const RefEntry* Find(const std::string& name) const;
};

std::string RefKey(const std::string& name);

// 讀 levels/reference.txt；失敗時 err 有英文訊息（含行號）
bool LoadReference(const std::string& path, Reference& out, std::string& err);

// ---------------------------------------------------------------- 技能樹
// levels/skilltree.txt：每個指令放在樹的哪裡（說明還是在 reference.txt）
struct SkillBranch {
    std::string title;                  // 分支標題（英文）；主幹是空字串
    unsigned color = 0;                 // 0xRRGGBB
    std::vector<std::string> names;     // reference.txt 的名稱（照條目的寫法）
    int line = 0;
};
struct SkillTree {
    SkillBranch trunk;                  // 最上面一排
    std::vector<SkillBranch> branches;  // 主幹下面一欄一欄
};
constexpr int SKILL_MAX_TRUNK = 11;     // 一排放得下的數量（畫面寬 1280）
constexpr int SKILL_MAX_BRANCHES = 11;  // 欄數上限；每欄的長度不限（太長會捲動）

// 讀 levels/skilltree.txt；名稱一定要在 ref 裡找得到、不能重複
bool LoadSkillTree(const std::string& path, const Reference& ref, SkillTree& out, std::string& err);

// 把範例變成可以組譯的程式：片段（沒有 PROC）會包進 main PROC … main ENDP
// lineOffset = 範例第 1 行在程式裡的前面多了幾行（包起來時是 1）
std::string ExampleProgram(const RefEntry& e, int* lineOffset = nullptr);
