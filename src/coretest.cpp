// =============================================================================
//  coretest.cpp — 不用畫面就能測組語核心的主控台程式
//
//    CoreTest --all                         跑 levels/levelNN.txt + solutions/levelNN.asm（回歸測試）
//    CoreTest <level.txt> <program.asm>     跑一個程式
//    CoreTest <level.txt> <program.asm> -v  每一步用 Irvine32 印出 CPU 狀態（Core_DumpState）
//
//  push 之前先跑一次 --all，確定沒有把別人的關卡弄壞。
// =============================================================================
#include "shared.h"
#include "program.h"
#include "level.h"
#include "util.h"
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

    std::printf("usage:\n  CoreTest --all\n  CoreTest <level number | level.txt> <program.asm> [-v]\n");
    return 2;
}
