// =============================================================================
//  coretest.cpp — 不用畫面就能測組語核心的主控台程式
//
//    CoreTest --all                         跑 series.txt 每一關 + solutions/<系列>/<名稱>.asm（回歸測試）
//    CoreTest <level.txt> <program.asm>     跑一個程式
//    CoreTest <level.txt> <program.asm> -v  每一步用 Irvine32 印出 CPU 狀態（Core_DumpState）
//    CoreTest --check                       檢查 levels/reference.txt：每關 new: 的指令都有說明，
//                                           範例組譯得過、只用到那一關開放的東西、放得進關卡簡報
//    CoreTest --curve                       學習曲線報表：每關新開放幾個、參考解答有沒有用到、積木數
//    CoreTest --board <class.txt>           離線班級排行榜：每行 <名字> <成績碼>（遊戲結算視窗按 Copy Code 拿到）
//    CoreTest --code <id> <積木> <時脈> <星星> [徽章]  做一個成績碼（測試用）
//
//  push 之前先跑一次 --all，確定沒有把別人的關卡弄壞。
// =============================================================================
#include "shared.h"
#include "program.h"
#include "level.h"
#include "util.h"
#include "reference.h"
#include "worldmap.h"
#include <set>
#include <cstdio>
#include <cstring>
#include <string>
#include <filesystem>
#include <map>
#include <algorithm>
#include <cctype>

// 跑一個程式；回傳 true = 過關。lock: random 的關卡用 seed 抽鎖值；quietWin = 過關時不印
// variant = 第幾張地圖（variant: 的關卡）
static bool RunOne(const LevelInfo& lv, const std::string& progPath, bool verbose,
                   uint32_t seed = 1, bool quietWin = false, int variant = 0) {
    std::string text;
    char head[128];
    std::string title = lv.title;
    if (lv.VariantCount() > 1)
        title += " [" + Lower(lv.VariantWord()) + " " + std::to_string(variant + 1) + "/" + std::to_string(lv.VariantCount()) + "]";
    if (lv.lockRandom) {
        LevelDef d = lv.def;
        RollLock(lv, d, seed);
        char t[16];
        std::snprintf(t, sizeof t, " [lock %04Xh]", d.lockValue);
        title += t;
    }
    std::snprintf(head, sizeof head, "%-3s %-22s %-18s", lv.code.c_str(), lv.id.c_str(), title.c_str());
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
    ApplyVariant(lv, g_level, variant);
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
    std::string detail = OutputFaultDetail();
    std::printf("%s FAULT  %s%s at %s  (clocks=%u)\n", head, FaultName(g_state.fault),
                detail.empty() ? "" : (" [" + detail + "]").c_str(), at.c_str(), g_state.clocks);
    return false;
}

// 鎖值隨機的關卡要用好幾個鎖值都過關才算過（擋掉把密碼寫死的解答）；
// 有 variant: 的關卡每張地圖都要過（擋掉數格子寫死的解答），每張印一行
static bool RunLevel(const LevelInfo& lv, const std::string& progPath, bool verbose) {
    const uint32_t kSeeds = lv.lockRandom ? 8 : 1;
    bool ok = true;
    for (int v = 0; v < lv.VariantCount(); v++) {
        bool vok = true;
        for (uint32_t s = 1; s < kSeeds && vok; s++)
            if (!RunOne(lv, progPath, verbose, s, true, v)) vok = false;
        if (vok) vok = RunOne(lv, progPath, verbose, kSeeds, false, v);
        ok = ok && vok;
    }
    return ok;
}

// 安靜地跑每張地圖、每個鎖值：全部過關才回傳 true，blocks / clocks = 積木數、最慢那次的時脈（徽章用）
static bool MeasureRun(const LevelInfo& lv, const std::string& text, int& blocks, int& clocks) {
    blocks = clocks = 0;
    Program p;
    LoadProgramText(text, p);
    if (!BuildProgram(p)) return false;
    int eb;
    if (!CheckAllowed(lv, p, eb).empty()) return false;
    const uint32_t kSeeds = lv.lockRandom ? 8 : 1;
    for (int v = 0; v < lv.VariantCount(); v++)
        for (uint32_t s = 1; s <= kSeeds; s++) {
            g_level = lv.def;
            ApplyVariant(lv, g_level, v);
            RollLock(lv, g_level, s);
            if (UploadProgram(p) != ASM_OK) return false;
            Core_Reset();
            int guard = 0;
            while (g_state.status <= ST_RUNNING && guard++ < 200000) Core_Step();
            if (g_state.status != ST_WON) return false;
            blocks = (int)g_blockCount;
            clocks = std::max(clocks, (int)g_state.clocks);
        }
    return true;
}

// badge:：每個徽章都要有人拿得到——參考解答，或 solutions/<id>.badge.asm（專門拿徽章的解答）
static int CheckBadges(const LevelInfo& lv) {
    if (lv.badges.empty()) return 0;
    int mask = 0, fails = 0;
    std::string who[8];
    for (const char* suffix : { ".asm", ".badge.asm" }) {
        std::string path = "solutions/" + lv.id + suffix, text;
        if (!ReadTextFile(path, text)) continue;
        int blocks, clocks;
        if (!MeasureRun(lv, text, blocks, clocks)) {
            std::printf("%-3s %-22s BADGE  FAIL  %s does not clear every map\n", lv.code.c_str(), lv.id.c_str(), path.c_str());
            fails++;
            continue;
        }
        int got = EarnedBadges(lv, text, blocks, clocks);
        for (int k = 0; k < (int)lv.badges.size(); k++)
            if ((got >> k & 1) && !(mask >> k & 1)) who[k] = path;
        mask |= got;
    }
    for (int k = 0; k < (int)lv.badges.size(); k++) {
        bool ok = mask >> k & 1;
        std::printf("%-3s %-22s BADGE  %-4s  %-14s (%s)%s\n", lv.code.c_str(), lv.id.c_str(), ok ? "OK" : "FAIL",
                    lv.badges[k].name.c_str(), BadgeRule(lv.badges[k]).c_str(),
                    ok ? ("  by " + who[k]).c_str() : "  - no solution earns it (add solutions/<id>.badge.asm)");
        if (!ok) fails++;
    }
    return fails;
}

// --board <檔案>：班級排行榜。每行 <名字> <成績碼>，同一個人同一關只算最好的一次（積木少優先，再比時脈）
static int Board(const LevelSet& set, const std::string& path) {
    int bad = 0;
    auto all = LoadClassScores(path, &bad);
    if (all.empty() && bad == 0) { std::printf("no scores in %s\n", path.c_str()); return 1; }
    std::map<std::string, std::map<std::string, ScoreEntry>> best;   // 關卡 → 名字 → 最好的一次
    for (auto& e : all) {
        auto& slot = best[e.id][e.name];
        if (slot.blocks == 0 || e.blocks < slot.blocks || (e.blocks == slot.blocks && e.clocks < slot.clocks)) slot = e;
    }
    std::map<std::string, int> points;                                 // 總排行：每關星星 + 徽章數
    for (auto& lv : set.levels) {
        auto it = best.find(lv.id);
        if (it == best.end()) continue;
        std::vector<ScoreEntry> rows;
        for (auto& kv : it->second) rows.push_back(kv.second);
        std::sort(rows.begin(), rows.end(), [](const ScoreEntry& x, const ScoreEntry& y) {
            return x.blocks != y.blocks ? x.blocks < y.blocks : x.clocks < y.clocks; });
        std::printf("\n%s %s %s\n", lv.code.c_str(), lv.id.c_str(), lv.title.c_str());
        int rank = 0;
        for (auto& r : rows) {
            int nb = 0;
            for (int k = 0; k < 8; k++) nb += r.badges >> k & 1;
            std::printf("  %2d. %-16s blocks %-4d clocks %-5d stars %d  badges %d\n", ++rank, r.name.c_str(), r.blocks, r.clocks, r.stars, nb);
            points[r.name] += r.stars + nb;
        }
    }
    std::vector<std::pair<int, std::string>> total;
    for (auto& kv : points) total.push_back({ -kv.second, kv.first });
    std::sort(total.begin(), total.end());
    std::printf("\nOverall (stars + badges)\n");
    for (size_t k = 0; k < total.size(); k++) std::printf("  %2d. %-16s %d\n", (int)k + 1, total[k].second.c_str(), -total[k].first);
    if (bad) std::printf("\n%d line(s) skipped: not '<name> <score code>' or the check digits do not match\n", bad);
    return 0;
}

// 跑參考解答拿積木數（--curve 用）；過不了回傳 -1
static int SolutionBlocks(const LevelInfo& lv) {
    std::string text;
    if (!ReadTextFile(SolutionPath(lv), text)) return -1;
    Program p;
    LoadProgramText(text, p);
    if (!BuildProgram(p)) return -1;
    g_level = lv.def;
    ApplyVariant(lv, g_level, 0);
    RollLock(lv, g_level, 1);
    if (UploadProgram(p) != ASM_OK) return -1;
    Core_Reset();
    int guard = 0;
    while (g_state.status <= ST_RUNNING && guard++ < 200000) Core_Step();
    return g_state.status == ST_WON ? (int)g_blockCount : -1;
}

// 參考解答有沒有用到 new: 的某一項（照字看：指令 / call 的程序名稱、data = 有 .data、PROC = 自己寫了程序）
static bool SolutionUses(const std::string& solution, const std::string& item) { return ProgramTextUses(solution, item); }

// ---------------------------------------------------------------- --curve
// 學習曲線報表（docs/關卡擴充計畫.md F3）：只是警告，不算錯誤
static int CurveReport(const LevelSet& set) {
    int warnings = 0;
    for (const auto& ser : set.series) {
        if (ser.levels.empty()) continue;
        std::printf("\n%s (%s)\n  %-4s %-24s %-4s %-6s %-7s %s\n", ser.title.c_str(), ser.id.c_str(),
                    "", "level", "new", "blocks", "x prev", "new items (* = not in the reference solution; a family like JA JAE JB JBE counts once)");
        int prevBlocks = -1;
        for (int li : ser.levels) {
            const LevelInfo& lv = set.levels[li];
            std::string sol;
            ReadTextFile(SolutionPath(lv), sol);
            int blocks = SolutionBlocks(lv);
            // 同一家族（例如 JA JAE JB JBE、PUSH POP）算一件新東西；家族裡有一個用到就不算「沒用到」
            static const std::vector<std::vector<std::string>> families = {
                { "ja", "jae", "jb", "jbe" }, { "jg", "jge", "jl", "jle" }, { "js", "jns" }, { "je", "jne" },
                { "push", "pop" }, { "pick", "drop" }, { "readint", "writeint" }, { "readlock", "unlock" },
                { "loopz", "loopnz" }, { "proc", "ret" }, { "data", "inc", "dec" }, { "dup", "addressing", "index" },
                { "jo", "jno" }, { "jp", "jnp" }, { "rol", "ror" }, { "sub", "sbb" },
            };
            auto familyOf = [&](const std::string& it) {
                std::string l = Lower(it);
                for (size_t f = 0; f < families.size(); f++)
                    for (auto& m : families[f]) if (m == l) return (int)f;
                return -1;
            };
            std::string items, warn;
            int unused = 0, things = 0;
            std::set<int> famSeen, famUsed;
            for (auto& it : lv.newItems) if (SolutionUses(sol, it) && familyOf(it) >= 0) famUsed.insert(familyOf(it));
            for (auto& it : lv.newItems) {
                bool used = SolutionUses(sol, it);
                int f = familyOf(it);
                items += " " + it + (used ? "" : "*");
                if (f < 0 || famSeen.insert(f).second) things++;
                if (!used && (f < 0 || !famUsed.count(f))) unused++;
            }
            char ratio[16] = "";
            if (prevBlocks > 0 && blocks > 0) std::snprintf(ratio, sizeof ratio, "%.1f", (double)blocks / prevBlocks);
            if (things > 3) warn += " [teaches " + std::to_string(things) + " things]";
            if (unused) warn += " [" + std::to_string(unused) + " unused]";
            if (prevBlocks > 0 && blocks > 2 * prevBlocks) warn += " [solution more than 2x longer]";
            if (blocks < 0) warn += " [solution does not pass]";
            std::printf("  %-4s %-24s %-4d %-6d %-7s%s%s\n", lv.code.c_str(), lv.id.c_str(), things, blocks,
                        ratio, items.c_str(), warn.empty() ? "" : ("   WARN" + warn).c_str());
            if (!warn.empty()) warnings++;
            if (blocks > 0) prevBlocks = blocks;
        }
    }
    std::printf("\n%d level(s) with warnings\n", warnings);
    return 0;
}

// ---------------------------------------------------------------- --check
// 關卡簡報的版面放得下多少（改 src/briefing.cpp 的版面時一起改）
constexpr size_t REF_SHORT_MAX = 40;        // short: 的字數
constexpr size_t REF_TEXT_MAX = 300;        // 全部 text: 加起來的字數
constexpr size_t REF_EXAMPLE_LINES = 9;     // 範例最多幾行
constexpr size_t REF_EXAMPLE_WIDTH = 56;    // 範例每行最多幾個字
constexpr size_t STARTER_WIDTH = 42;        // 起始程式、參考解答每行最多幾個字（含縮排）：程式區只放得下這麼寬

static bool IsAscii(const std::string& s) {
    for (unsigned char c : s) if (c >= 128) return false;
    return true;
}

// ---------------------------------------------------------------- 玩法不變檢查（關卡改寫計畫 E3）
//  tests/baseline/levels/<關卡 id>.txt 是改寫前的關卡檔。改寫後的地圖可以變大、加裝飾，
//  但「玩法區」= 基準地圖上所有不是牆的格子，要整塊平移（用 @ 算平移量）、一格都不能改；
//  緊貼玩法區上下左右的牆要還是牆（或在地圖外）；玩法區以外只能是 # 或 .；地圖以外的欄位要一模一樣。
//  有問題回傳第一個不一樣的地方（空字串 = 沒問題）。
static char MapCharAt(const std::vector<std::string>& rows, int x, int y) {
    int w = 0;
    for (auto& r : rows) w = std::max(w, (int)r.size());
    if (y < 0 || y >= (int)rows.size() || x < 0 || x >= w) return 0;        // 地圖外
    if (x >= (int)rows[y].size()) return '#';                                // 比較短的行後面是牆
    return rows[y][x] == ' ' ? '.' : rows[y][x];
}

static char ParamAt(const std::vector<std::string>& rows, int x, int y) {
    if (y < 0 || y >= (int)rows.size() || x < 0 || x >= (int)rows[y].size()) return '0';
    char c = (char)std::tolower((unsigned char)rows[y][x]);
    return std::isxdigit((unsigned char)c) ? c : '0';
}

static bool FindRobot(const std::vector<std::string>& rows, int& rx, int& ry) {
    for (int y = 0; y < (int)rows.size(); y++)
        for (int x = 0; x < (int)rows[y].size(); x++)
            if (rows[y][x] == '@') { rx = x; ry = y; return true; }
    return false;
}

static std::string Show(char c) { return c == 0 ? std::string("outside the map") : std::string("'") + c + "'"; }

static std::string CheckPlayArea(const std::string& basePath, const std::string& newPath) {
    LevelText b, n;
    std::string err;
    if (!ReadLevelText(basePath, b, err) || !ReadLevelText(newPath, n, err)) return err;
    char buf[200];
    // 地圖以外的欄位：一模一樣（順序也一樣）
    for (size_t i = 0; i < std::max(b.fields.size(), n.fields.size()); i++) {
        if (i < b.fields.size() && i < n.fields.size() && b.fields[i] == n.fields[i]) continue;
        if (i >= n.fields.size()) return "'" + b.fields[i].first + ":' (baseline line " + std::to_string(b.fieldLines[i]) + ") is missing";
        if (i >= b.fields.size()) return "line " + std::to_string(n.fieldLines[i]) + ": '" + n.fields[i].first + ":' is not in the baseline";
        return "line " + std::to_string(n.fieldLines[i]) + ": '" + n.fields[i].first + ": " + n.fields[i].second +
               "' differs from the baseline (line " + std::to_string(b.fieldLines[i]) + ": '" + b.fields[i].first + ": " + b.fields[i].second + "')";
    }
    int bx, by, nx, ny;
    if (!FindRobot(b.map, bx, by)) return "baseline map has no robot '@'";
    if (!FindRobot(n.map, nx, ny)) return "map has no robot '@'";
    int dx = nx - bx, dy = ny - by;
    // 1. 玩法區（基準地圖上不是牆的格子）平移後要一模一樣，params 也一樣
    std::set<std::pair<int, int>> play;                     // 新地圖上的座標
    for (int y = 0; y < (int)b.map.size(); y++)
        for (int x = 0; x < (int)b.map[y].size(); x++) {
            char c = MapCharAt(b.map, x, y);
            if (c == '#' || c == 0) continue;
            play.insert({ x + dx, y + dy });
            char f = MapCharAt(n.map, x + dx, y + dy);
            if (f != c) {
                std::snprintf(buf, sizeof buf, "(%d,%d) should be '%c' (baseline (%d,%d)), found %s", x + dx, y + dy, c, x, y, Show(f).c_str());
                return buf;
            }
            char bp = ParamAt(b.params, x, y), np = ParamAt(n.params, x + dx, y + dy);
            if (bp != np) {
                std::snprintf(buf, sizeof buf, "(%d,%d) params should be '%c' (baseline (%d,%d)), found '%c'", x + dx, y + dy, bp, x, y, np);
                return buf;
            }
        }
    // 2. 緊貼玩法區上下左右的格子（包含基準地圖外面那一圈）要是牆或在地圖外
    static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
    for (auto& p : play)
        for (int d = 0; d < 4; d++) {
            std::pair<int, int> q = { p.first + DX[d], p.second + DY[d] };
            if (play.count(q)) continue;
            char f = MapCharAt(n.map, q.first, q.second);
            if (f != '#' && f != 0) {
                std::snprintf(buf, sizeof buf, "(%d,%d) must stay a wall (next to the play area), found %s", q.first, q.second, Show(f).c_str());
                return buf;
            }
        }
    // 3. 玩法區以外只能是 # 或 .（不能多放位元、門、病毒…）
    for (int y = 0; y < (int)n.map.size(); y++)
        for (int x = 0; x < (int)n.map[y].size(); x++) {
            char f = MapCharAt(n.map, x, y);
            if (f == '#' || f == '.' || play.count({ x, y })) continue;
            std::snprintf(buf, sizeof buf, "(%d,%d) is outside the play area: only '#' or '.' allowed there, found '%c'", x, y, f);
            return buf;
        }
    return "";
}

static int CheckReference(const LevelSet& set) {
    const std::vector<LevelInfo>& levels = set.levels;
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
        std::snprintf(where, sizeof where, "%s %s", lv.id.c_str(), lv.title.c_str());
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
                    std::snprintf(where, sizeof where, "%s %s", lv.id.c_str(), lv.title.c_str());
                    fail(where, "'" + e->name + "' is not in levels/skilltree.txt");
                }
            }
        for (auto& k : onTree)
            if (!taught.count(k)) fail("levels/skilltree.txt", "'" + ref.Find(k)->name + "' is not in any level's new: (it would never light up)");
    }
    // 4. 系列：每個關卡檔都在 series.txt 裡（不然玩不到）、每關都有參考解答
    std::set<std::string> listed;
    for (auto& lv : levels) listed.insert(lv.file);
    std::error_code ec;
    for (auto& ent : std::filesystem::recursive_directory_iterator("levels", ec)) {
        if (!ent.is_regular_file() || ent.path().extension() != ".txt") continue;
        std::string rel = ent.path().generic_string();
        if (ent.path().parent_path() == std::filesystem::path("levels")) continue;   // levels/ 底下的資料檔
        if (!listed.count(rel)) fail(rel, "is not listed in levels/series.txt (nobody can play it)");
    }
    for (auto& lv : levels) {
        std::string tmp;
        if (!ReadTextFile(SolutionPath(lv), tmp)) { fail(lv.id, "has no reference solution " + SolutionPath(lv)); continue; }
        int ln = 0;
        for (auto& l : SplitLines(tmp)) {
            ln++;
            if (l.size() > STARTER_WIDTH)
                fail(SolutionPath(lv), "line " + std::to_string(ln) + " is longer than " + std::to_string(STARTER_WIDTH) +
                                       " characters (the program pane cuts it off)");
        }
    }
    // 5. 解鎖：跳過教學關、主幹其他關都破了的玩家，每個系列的第一關都要能開（沒有地圖時的規則；地圖版在 6.）
    Progress skipTutorial;
    const SeriesInfo& trunk = set.series[0];
    for (size_t k = 1; k < trunk.levels.size(); k++) skipTutorial.rec[levels[trunk.levels[k]].id].stars = 1;
    std::vector<int> firstOfSeries;
    for (auto& ser : set.series)
        if (!ser.levels.empty() && ser.after.size() == 1 && ser.after[0] == trunk.id) firstOfSeries.push_back(ser.levels[0]);
    for (int li : firstOfSeries)
        if (!IsUnlocked(skipTutorial, set, li))
            fail(levels[li].id, "stays locked for a player who skipped the tutorial and cleared the rest of " + trunk.id);
    // 6. 世界地圖：讀得到、每關都在圖上（LoadWorldMap 會檢查），而且銅線接法跟系列順序一致：
    //    新存檔只有起點和它旁邊開放；每一關在「它前面該破的都破了」的時候開放、在那之前不開放
    WorldMap wm;
    if (!LoadWorldMap("levels/map.txt", set, wm, err)) fail("levels/map.txt", err);
    else {
        auto openList = [&](const Progress& pr) {
            std::string out;
            for (int i = 0; i < (int)levels.size(); i++) if (!levels[i].custom && IsUnlockedOnMap(wm, set, pr, i)) out += " " + levels[i].code;
            return out;
        };
        Progress fresh;
        std::printf("  map: new save opens%s\n", openList(fresh).c_str());
        for (int li : firstOfSeries)
            if (!IsUnlockedOnMap(wm, set, skipTutorial, li))
                fail(levels[li].id, "stays locked on the map for a player who skipped the tutorial and cleared the rest of " + trunk.id);
        for (int i = 0; i < (int)levels.size(); i++) {
            const LevelInfo& lv = levels[i];
            if (lv.custom) continue;                            // 自訂關卡不在地圖上
            const SeriesInfo& ser = set.series[lv.series];
            // 前面該破的：前置系列的每一關 + 同系列前面的關卡
            Progress pr;
            std::set<int> pre;
            std::vector<int> todo;
            for (auto& af : ser.after) for (int k = 0; k < (int)set.series.size(); k++) if (set.series[k].id == af) todo.push_back(k);
            while (!todo.empty()) {
                int k = todo.back(); todo.pop_back();
                if (!pre.insert(k).second) continue;
                for (auto& af : set.series[k].after) for (int j = 0; j < (int)set.series.size(); j++) if (set.series[j].id == af) todo.push_back(j);
            }
            for (int k : pre) for (int li : set.series[k].levels) pr.rec[levels[li].id].stars = 1;
            for (int k = 0; k < lv.inSeries; k++) pr.rec[levels[ser.levels[k]].id].stars = 1;
            if (!IsUnlockedOnMap(wm, set, pr, i))
                fail(lv.id, "is still locked on the map after everything before it is cleared (check the copper lines in levels/map.txt)");
            // 少破一關（同系列前一關，或前置系列的最後一關）就不該開放；起點和它旁邊的除外
            bool besideStart = false;
            for (int e : wm.nodes[wm.start].edges)
                if (wm.edges[e].a == wm.levelNode[i] || wm.edges[e].b == wm.levelNode[i]) besideStart = true;
            if (wm.levelNode[i] == wm.start || besideStart) continue;
            int skip = lv.inSeries > 0 ? lv.prev : -1;
            if (skip < 0 && !pre.empty()) {
                for (int k : pre) if (!set.series[k].levels.empty() && set.series[k].after.empty()) skip = set.series[k].levels.back();
            }
            if (skip >= 0) {
                pr.rec[levels[skip].id].stars = 0;
                if (IsUnlockedOnMap(wm, set, pr, i))
                    fail(lv.id, "opens on the map before " + levels[skip].id + " is cleared (check the copper lines in levels/map.txt)");
            }
        }
    }
    // 7. 玩法不變：有基準檔（tests/baseline/levels/<id>.txt）的關卡，玩法區要跟基準檔一模一樣
    int baselines = 0;
    for (auto& lv : levels) {
        std::string base = "tests/baseline/levels/" + lv.id + ".txt";
        if (!std::filesystem::exists(base)) continue;
        baselines++;
        std::string why = CheckPlayArea(base, lv.file);
        if (!why.empty()) fail(lv.id, why);
    }
    // 8. 起始程式 code:：拿掉有 ? 的行（要玩家填的空）之後要組譯得過、只用這關開放的指令，而且直接跑不能過關
    for (auto& lv : levels) {
        if (lv.starter.empty()) continue;
        std::string kept;
        for (auto& l : SplitLines(lv.starter)) {
            if (l.size() > STARTER_WIDTH)
                fail(lv.id, "code: line is longer than " + std::to_string(STARTER_WIDTH) + " characters (the program pane cuts it off): " + l);
            if (l.find('?') == std::string::npos) kept += l + "\n";
        }
        Program p;
        LoadProgramText(kept, p);
        if (!BuildProgram(p)) { fail(lv.id, "code: line " + std::to_string(p.errorLine) + ": " + p.error); continue; }
        int eb;
        std::string why = CheckAllowed(lv, p, eb);
        if (!why.empty()) { fail(lv.id, "code: uses something this level does not have: " + why); continue; }
        g_level = lv.def;
        ApplyVariant(lv, g_level, 0);
        RollLock(lv, g_level, 1);
        if (UploadProgram(p) != ASM_OK) { fail(lv.id, "code: " + p.error); continue; }
        Core_Reset();
        int guard = 0;
        while (g_state.status <= ST_RUNNING && guard++ < 200000) Core_Step();
        if (g_state.status == ST_WON) fail(lv.id, "code: already solves the level - leave something for the player");
    }
    // 9. 輸出關不能寫死答案：goal: output 的關卡至少要有兩組不一樣的輸出（variant: + vinput: / voutput:），
    //    不然只寫 mov ax, <答案> / call WriteInt 的程式也能過關（issue #33 的 Diff 5 塊三星）
    int outputLevels = 0;
    for (auto& lv : levels) {
        if (!(lv.def.goal & (GOAL_ALL_OUTPUT | GOAL_MEM))) continue;
        outputLevels++;
        std::set<std::vector<int16_t>> answers;
        for (int k = 0; k < lv.VariantCount(); k++) {
            LevelDef d = lv.def;
            ApplyVariant(lv, d, k);
            std::vector<int16_t> ans(d.outputs, d.outputs + d.noutputs);
            ans.insert(ans.end(), d.memWant, d.memWant + d.nmem);       // goal: mem 的答案也算
            answers.insert(ans);
        }
        if (answers.size() < 2)
            fail(lv.id, "goal: output / mem with only one answer - a program that just writes it wins. "
                        "Add a variant: with vinput: / voutput: (see levels/README.md)");
    }
    // 10. badge:：比三星難才有意義（積木 / 時脈比星星目標少），without 的項目這關要開放（不然一定拿得到）。
    //     拿不拿得到由 --all 檢查（參考解答或 solutions/<id>.badge.asm）
    int badges = 0;
    for (auto& lv : levels)
        for (auto& b : lv.badges) {
            badges++;
            if (b.kind == "blocks" && b.n >= lv.def.starBlocks)
                fail(lv.id, "badge: blocks " + std::to_string(b.n) + " is not harder than the star target (" + std::to_string(lv.def.starBlocks) + ")");
            if (b.kind == "clocks" && lv.def.starClocks > 0 && b.n >= lv.def.starClocks)
                fail(lv.id, "badge: clocks " + std::to_string(b.n) + " is not harder than the star target (" + std::to_string(lv.def.starClocks) + ")");
            if (b.kind == "without" && !IsAllowedIn(lv, b.item))
                fail(lv.id, "badge: without " + b.item + " - the level does not have it anyway");
        }
    for (auto& e : set.customErrors) fail("levels/custom", e);
    // 11. text: 顯示在關卡畫面最上面一行，太長會被切掉
    for (auto& lv : levels)
        if (lv.text.size() > 90) fail(lv.id, "text: is " + std::to_string(lv.text.size()) + " characters; the top bar fits 90");
    // 12. 中文翻譯表（assets/lang/zh-TW.txt）：故事關卡的 title: 和 text: 都要有翻譯
    {
        std::string zh;
        if (ReadTextFile("assets/lang/zh-TW.txt", zh)) {
            std::set<std::string> keys;
            for (auto& line : SplitLines(zh)) {
                size_t k = line.find(" => ");
                if (k != std::string::npos && !line.empty() && line[0] != '#') keys.insert(Trim(line.substr(0, k)));
            }
            for (auto& lv : levels) {
                if (lv.custom) continue;
                if (!keys.count(lv.title)) fail(lv.id, "title: has no Chinese line in assets/lang/zh-TW.txt (" + lv.title + " => ...)");
                if (!keys.count(lv.text)) fail(lv.id, "text: has no Chinese line in assets/lang/zh-TW.txt");
            }
        } else fail("assets/lang/zh-TW.txt", "cannot read the Chinese translation table");
    }
    std::printf("badges: %d\n", badges);
    std::printf("\nreference.txt: %d entries, %d level items checked; skilltree.txt: %d nodes; %d series, %d levels; map.txt: %d nodes; "
                "play area vs baseline: %d levels; output levels checked for 2+ answers: %d; %d problem(s)\n",
                (int)ref.entries.size(), items, treeNodes, (int)set.series.size(), (int)levels.size(), (int)wm.nodes.size(), baselines, outputLevels, problems);
    return problems ? 1 : 0;
}

int main(int argc, char** argv) {
    ChangeToProjectRoot();      // 從 bin/Debug 執行也找得到 levels 資料夾
    char msg[256];
    if (!CheckCoreLayout(msg, sizeof msg)) {
        std::printf("LAYOUT ERROR: %s\n", msg);
        return 100;
    }
    LevelSet set;
    std::string err;
    if (!LoadAllLevels("levels", set, err)) {
        std::printf("LEVEL ERROR: %s\n", err.c_str());
        return 101;
    }
    const std::vector<LevelInfo>& levels = set.levels;

    if (argc >= 2 && std::strcmp(argv[1], "--all") == 0) {
        int won = 0, total = 0;
        std::vector<int> serWon(set.series.size()), serTotal(set.series.size());
        for (auto& lv : levels) {
            std::string sol = SolutionPath(lv);
            std::string tmp;
            if (!ReadTextFile(sol, tmp)) { std::printf("%-3s %-22s %-18s SKIP   (no solution yet)\n", lv.code.c_str(), lv.id.c_str(), lv.title.c_str()); continue; }
            total++;
            serTotal[lv.series]++;
            if (RunLevel(lv, sol, false)) { won++; serWon[lv.series]++; }
        }
        int badgeFails = 0;
        for (auto& lv : levels) badgeFails += CheckBadges(lv);
        std::printf("\n");
        for (size_t i = 0; i < set.series.size(); i++)
            if (serTotal[i] > 0) std::printf("%s %d/%d  ", set.series[i].id.c_str(), serWon[i], serTotal[i]);
        std::printf("\n%d / %d solutions pass\n", won, total);
        if (badgeFails) std::printf("%d badge problem(s)\n", badgeFails);
        return total - won + badgeFails;
    }

    if (argc >= 2 && std::strcmp(argv[1], "--check") == 0) return CheckReference(set);
    if (argc >= 2 && std::strcmp(argv[1], "--curve") == 0) return CurveReport(set);
    if (argc >= 3 && std::strcmp(argv[1], "--board") == 0) return Board(set, argv[2]);
    // --code <關卡> <積木> <時脈> <星星> [徽章]：做一個成績碼（測試、示範用）
    if (argc >= 6 && std::strcmp(argv[1], "--code") == 0) {
        std::printf("%s\n", MakeScoreCode(argv[2], std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]), argc >= 7 ? std::atoi(argv[6]) : 0).c_str());
        return 0;
    }

    // --progress：讀 saves/progress.txt（舊格式會轉換成新格式），印出每關紀錄
    if (argc >= 2 && std::strcmp(argv[1], "--progress") == 0) {
        Progress pr;
        std::string note;
        // 只讀不寫：舊格式在記憶體裡換成新 id 給你看，真正的轉換（搬檔、改存檔）留給遊戲啟動時做
        if (!LoadProgress("saves/progress.txt", set, pr, &note, false)) { std::printf("no saves/progress.txt\n"); return 1; }
        if (!note.empty()) std::printf("%s\n", note.c_str());
        for (auto& lv : levels) {
            auto it = pr.rec.find(lv.id);
            if (it == pr.rec.end()) continue;
            std::printf("%-3s %-22s stars=%d blocks=%d clocks=%d\n", lv.code.c_str(), lv.id.c_str(),
                        it->second.stars, it->second.bestBlocks, it->second.bestClocks);
        }
        std::printf("total stars: %d / %d\n", TotalStars(pr, set), (int)levels.size() * 3);
        return 0;
    }

    if (argc >= 3) {
        bool verbose = argc >= 4 && std::strcmp(argv[3], "-v") == 0;
        LevelInfo lv;
        std::string path = argv[1];
        // 可以直接給關卡 id 或顯示編號，例如 CoreTest dev/adder my.asm、CoreTest D2 my.asm
        int idx = set.Find(path);
        if (idx >= 0) lv = levels[idx];
        else {
            bool found = false;
            for (auto& l : levels) if (l.file == path || l.file == "levels/" + path) { lv = l; found = true; }
            if (!found && !LoadLevelFile(path, lv, err)) { std::printf("LEVEL ERROR: %s\n", err.c_str()); return 101; }
        }
        return RunLevel(lv, argv[2], verbose) ? 0 : 1;
    }

    std::printf("usage:\n  CoreTest --all\n  CoreTest --check\n  CoreTest --curve\n  CoreTest --progress\n  CoreTest --board <class.txt>\n  CoreTest --code <level id> <blocks> <clocks> <stars> [badges]\n  CoreTest <level id | code | level.txt> <program.asm> [-v]\n    (level id = dev/adder, code = D2)\n");
    return 2;
}
