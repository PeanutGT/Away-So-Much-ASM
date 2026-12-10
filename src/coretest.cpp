// =============================================================================
//  coretest.cpp — 不用畫面就能測組語核心的主控台程式
//
//    CoreTest --all                         跑 levels/levelNN.txt + solutions/levelNN.asm（回歸測試）
//    CoreTest <level.txt> <program.asm>     跑一個程式
//    CoreTest <level.txt> <program.asm> -v  每一步用 Irvine32 印出 CPU 狀態（Core_DumpState）
//    CoreTest --check                       檢查 levels/reference.txt：每關 new: 的指令都有說明，
//                                           範例組譯得過、只用到那一關開放的東西、放得進關卡簡報
//
//  push 之前先跑一次 --all，確定沒有把別人的關卡弄壞。
// =============================================================================
#include "shared.h"
#include "program.h"
#include "level.h"
#include "util.h"
#include "reference.h"
#include <set>
#include <cstdio>
#include <cstring>
#include <string>

// 跑一個程式；回傳 true = 過關。lock: random 的關卡用 seed 抽鎖值；quietWin = 過關時不印
static bool RunOne(const LevelInfo& lv, const std::string& progPath, bool verbose,
                   uint32_t seed = 1, bool quietWin = false) {
    std::string text;
    char head[128];
    if (lv.lockRandom) {
        LevelDef d = lv.def;
        RollLock(lv, d, seed);
        char t[64];
        std::snprintf(t, sizeof t, "%s [lock %04Xh]", lv.title.c_str(), d.lockValue);
        std::snprintf(head, sizeof head, "level%02d %-18s", lv.number, t);
    } else std::snprintf(head, sizeof head, "level%02d %-18s", lv.number, lv.title.c_str());
    if (!ReadTextFile(progPath, text)) {
        std::printf("%s SKIP   (no %s)\n", head, progPath.c_str());
        return false;
    }
    Program p;
    LoadProgramText(text, p);
    if (!BuildProgram(p)) {
        std::printf("%s ERROR  line %d: %s\n", head, p.errorLine, p.error.c_str());
        return false;
    }
    int eb;
    std::string why = CheckAllowed(lv, p, eb);
    if (!why.empty()) {
        std::printf("%s ERROR  %s%s\n", head, why.c_str(),
                    eb >= 0 ? (" (line " + std::to_string(p.code[eb].line) + ")").c_str() : "");
        return false;
    }
    g_level = lv.def;
    RollLock(lv, g_level, seed);
    if (UploadProgram(p) != ASM_OK) {
        std::printf("%s ERROR  line %d: %s\n", head, p.errorLine, p.error.c_str());
        return false;
    }
    Core_Reset();
    int guard = 0;
    while (g_state.status <= ST_RUNNING && guard++ < 200000) {
        Core_Step();
        if (verbose) { std::fflush(stdout); Core_DumpState(); }
    }
    if (g_state.status == ST_WON) {
        if (quietWin) return true;
        std::printf("%s WON    stars=%d  blocks=%d (target %d)  clocks=%u (target %d)\n", head,
                    g_state.stars, g_blockCount, g_level.starBlocks, g_state.clocks, g_level.starClocks);
        return true;
    }
    int ip = g_state.curIP;
    std::string at = ip < (int)p.code.size()
        ? "line " + std::to_string(p.code[ip].line) + ": " + p.code[ip].text
        : "end of program";
    std::printf("%s FAULT  %s at %s  (clocks=%u)\n", head, FaultName(g_state.fault), at.c_str(), g_state.clocks);
    return false;
}

// 鎖值隨機的關卡要用好幾個鎖值都過關才算過（擋掉把密碼寫死的解答）
static bool RunLevel(const LevelInfo& lv, const std::string& progPath, bool verbose) {
    if (!lv.lockRandom) return RunOne(lv, progPath, verbose);
    const uint32_t kSeeds = 8;
    for (uint32_t s = 1; s < kSeeds; s++)
        if (!RunOne(lv, progPath, verbose, s, true)) return false;
    return RunOne(lv, progPath, verbose, kSeeds);
}

// ---------------------------------------------------------------- --check
// 關卡簡報的版面放得下多少（改 src/briefing.cpp 的版面時一起改）
constexpr size_t REF_SHORT_MAX = 40;        // short: 的字數
constexpr size_t REF_TEXT_MAX = 300;        // 全部 text: 加起來的字數
constexpr size_t REF_EXAMPLE_LINES = 9;     // 範例最多幾行
constexpr size_t REF_EXAMPLE_WIDTH = 56;    // 範例每行最多幾個字

static bool IsAscii(const std::string& s) {
    for (unsigned char c : s) if (c >= 128) return false;
    return true;
}

static int CheckReference(const std::vector<LevelInfo>& levels) {
    const char* path = "levels/reference.txt";
    Reference ref;
    std::string err;
    if (!LoadReference(path, ref, err)) { std::printf("REFERENCE ERROR: %s\n", err.c_str()); return 1; }
    int problems = 0;
    auto fail = [&](const std::string& where, const std::string& what) {
        std::printf("  %-28s %s\n", where.c_str(), what.c_str());
        problems++;
    };

    // 1. 每個條目本身：欄位齊全、放得進簡報（遊戲字型只有英文，所以只能用 ASCII）
    for (const auto& kv : ref.entries) {
        const RefEntry& e = kv.second;
        std::string w = "[" + e.name + "] line " + std::to_string(e.line);
        if (!e.alias.empty()) {
            if (!ref.Find(e.name)) fail(w, "alias: points to a missing entry '" + e.alias + "'");
            continue;
        }
        if (e.syntax.empty()) fail(w, "missing syntax:");
        if (e.brief.empty()) fail(w, "missing short:");
        if (e.brief.size() > REF_SHORT_MAX) fail(w, "short: is longer than " + std::to_string(REF_SHORT_MAX) + " characters");
        size_t textLen = 0;
        for (auto& t : e.text) textLen += t.size() + 1;
        if (textLen > REF_TEXT_MAX) fail(w, "text: is " + std::to_string(textLen) + " characters, the briefing fits " + std::to_string(REF_TEXT_MAX));
        if (e.example.empty()) fail(w, "missing example:");
        if (e.example.size() > REF_EXAMPLE_LINES) fail(w, "example: has more than " + std::to_string(REF_EXAMPLE_LINES) + " lines");
        for (auto& l : e.example)
            if (l.size() > REF_EXAMPLE_WIDTH) fail(w, "example line is longer than " + std::to_string(REF_EXAMPLE_WIDTH) + " characters: " + l);
        bool ascii = IsAscii(e.syntax) && IsAscii(e.brief);
        for (auto& t : e.text) ascii = ascii && IsAscii(t);
        for (auto& l : e.example) ascii = ascii && IsAscii(l);
        if (!ascii) fail(w, "non-ASCII text (the game font has English letters only)");
    }

    // 2. 每關 new: 的東西都有說明；範例組譯得過，而且只用到那一關開放的東西（不會用到還沒學的指令）
    int items = 0;
    for (const auto& lv : levels) {
        char where[64];
        std::snprintf(where, sizeof where, "level%02d %s", lv.number, lv.title.c_str());
        if (lv.newItems.empty()) std::printf("  %-28s (no new: - the briefing shows the mission only)\n", where);
        for (const auto& item : lv.newItems) {
            items++;
            const RefEntry* e = ref.Find(item);
            if (!e) { fail(where, "no entry for '" + item + "' in " + path); continue; }
            if (e->example.empty()) continue;
            int offset = 0;
            Program p;
            LoadProgramText(ExampleProgram(*e, &offset), p);
            std::string what = "example of [" + e->name + "]";
            if (!BuildProgram(p)) {
                fail(where, what + " line " + std::to_string(p.errorLine - offset) + ": " + p.error);
                continue;
            }
            int eb;
            std::string why = CheckAllowed(lv, p, eb);
            if (!why.empty()) { fail(where, what + " uses something this level does not have: " + why); continue; }
            g_level = lv.def;
            if (UploadProgram(p) != ASM_OK)
                fail(where, what + " line " + std::to_string(p.errorLine - offset) + ": " + p.error);
        }
    }
    // 3. 技能樹：每關 new: 的指令都在樹上、樹上每個指令都有某一關教（不然永遠點不亮）
    SkillTree tree;
    int treeNodes = 0;
    if (!LoadSkillTree("levels/skilltree.txt", ref, tree, err)) fail("levels/skilltree.txt", err);
    else {
        std::set<std::string> onTree, taught;
        auto add = [&](const SkillBranch& b) { for (auto& n : b.names) { onTree.insert(RefKey(n)); treeNodes++; } };
        add(tree.trunk);
        for (auto& b : tree.branches) add(b);
        for (const auto& lv : levels)
            for (const auto& item : lv.newItems) {
                const RefEntry* e = ref.Find(item);
                if (!e) continue;                               // 上面已經報過
                taught.insert(RefKey(e->name));
                if (!onTree.count(RefKey(e->name))) {
                    char where[64];
                    std::snprintf(where, sizeof where, "level%02d %s", lv.number, lv.title.c_str());
                    fail(where, "'" + e->name + "' is not in levels/skilltree.txt");
                }
            }
        for (auto& k : onTree)
            if (!taught.count(k)) fail("levels/skilltree.txt", "'" + ref.Find(k)->name + "' is not in any level's new: (it would never light up)");
    }
    std::printf("\nreference.txt: %d entries, %d level items checked; skilltree.txt: %d nodes; %d problem(s)\n",
                (int)ref.entries.size(), items, treeNodes, problems);
    return problems ? 1 : 0;
}

int main(int argc, char** argv) {
    ChangeToProjectRoot();      // 從 bin/Debug 執行也找得到 levels 資料夾
    char msg[256];
    if (!CheckCoreLayout(msg, sizeof msg)) {
        std::printf("LAYOUT ERROR: %s\n", msg);
        return 100;
    }
    std::vector<LevelInfo> levels;
    std::string err;
    if (!LoadAllLevels("levels", levels, err)) {
        std::printf("LEVEL ERROR: %s\n", err.c_str());
        return 101;
    }

    if (argc >= 2 && std::strcmp(argv[1], "--all") == 0) {
        int won = 0, total = 0;
        for (auto& lv : levels) {
            std::string sol = SolutionPath(lv.number);
            std::string tmp;
            if (!ReadTextFile(sol, tmp)) { std::printf("level%02d %-18s SKIP   (no solution yet)\n", lv.number, lv.title.c_str()); continue; }
            total++;
            if (RunLevel(lv, sol, false)) won++;
        }
        std::printf("\n%d / %d solutions pass\n", won, total);
        return total - won;
    }

    if (argc >= 2 && std::strcmp(argv[1], "--check") == 0) return CheckReference(levels);

    if (argc >= 3) {
        bool verbose = argc >= 4 && std::strcmp(argv[3], "-v") == 0;
        LevelInfo lv;
        std::string path = argv[1];
        // 可以直接給關卡編號，例如 CoreTest 3 my.asm
        int n;
        if (ParseNumber(path, n) && n >= 0 && n < LEVEL_COUNT) lv = levels[n];
        else {
            bool found = false;
            for (auto& l : levels) if (l.file == path || l.file == "levels/" + path) { lv = l; found = true; }
            if (!found && !LoadLevelFile(path, lv, err)) { std::printf("LEVEL ERROR: %s\n", err.c_str()); return 101; }
        }
        return RunLevel(lv, argv[2], verbose) ? 0 : 1;
    }

    std::printf("usage:\n  CoreTest --all\n  CoreTest --check\n  CoreTest <level number | level.txt> <program.asm> [-v]\n");
    return 2;
}
