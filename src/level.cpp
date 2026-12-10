// =============================================================================
//  level.cpp — 關卡檔讀取、指令開放檢查、進度存檔
// =============================================================================
#include "level.h"
#include "util.h"
#include <cstdio>
#include <cstring>

static int ParseDir(const std::string& s) {
    std::string l = Lower(s);
    if (l == "up" || l == "u")    return DIR_UP;
    if (l == "right" || l == "r") return DIR_RIGHT;
    if (l == "down" || l == "d")  return DIR_DOWN;
    if (l == "left" || l == "l")  return DIR_LEFT;
    return -1;
}

// 地圖字元 → 格子代碼
static int TileFromChar(char c) {
    switch (c) {
    case '.': case ' ': case '@': case 'X': case 'Y': return T_EMPTY;
    case '#': return T_WALL;
    case '*': return T_BIT;
    case 'P': return T_PACKET;
    case 'S': return T_SLOT;
    case 'E': return T_EXIT;
    case 'D': return T_DOOR;
    case 'd': return T_DOOR_OPEN;
    case 'W': return T_SWITCH;
    case 'L': return T_LOCK;
    case '~': return T_ICE;
    case 'O': return T_PORTAL;
    case '^': return T_BELT | (DIR_UP << 4);
    case '>': return T_BELT | (DIR_RIGHT << 4);
    case 'v': return T_BELT | (DIR_DOWN << 4);
    case '<': return T_BELT | (DIR_LEFT << 4);
    case 'I': return T_INPUT;
    case 'U': return T_OUTPUT;
    }
    return -1;
}

// 名稱（指令、別名、機器人程序、data、proc）→ 開放
static bool AllowItem(LevelInfo& lv, const std::string& item, std::string& err) {
    std::string l = Lower(item);
    if (l == "all") {                            // 測試關卡用：全部開放
        for (int op = OP_FIRST_REAL; op < OP_COUNT; op++) lv.allowedOps.insert(op);
        for (int bi = 0; bi < BI_COUNT; bi++) lv.allowedBuiltins.insert(bi);
        lv.allowData = lv.allowProc = true;
        return true;
    }
    if (l == "data" || l == ".data") { lv.allowData = true; return true; }
    if (l == "proc")                 { lv.allowProc = true; lv.allowedOps.insert(OP_CALL); return true; }
    if (l == "endp" || l == "offset" || l == "ptr" || l == "type" || l == "lengthof" || l == "sizeof")
        return true;                             // 只是顯示用的名稱
    int op = LookupMnemonic(l);
    if (op >= 0) { lv.allowedOps.insert(op); return true; }
    int bi = LookupBuiltin(l);
    if (bi >= 0) { lv.allowedBuiltins.insert(bi); lv.allowedOps.insert(OP_CALL); return true; }
    err = "Unknown name in 'new:': " + item;
    return false;
}

bool IsAllowedIn(const LevelInfo& lv, const std::string& name) {
    std::string l = Lower(name);
    if (l == "data" || l == ".data") return lv.allowData;
    if (l == "proc") return lv.allowProc;
    int op = LookupMnemonic(l);
    if (op >= 0) return lv.allowedOps.count(op) > 0;
    int bi = LookupBuiltin(l);
    if (bi >= 0) return lv.allowedBuiltins.count(bi) > 0;
    return false;
}

bool LoadLevelFile(const std::string& path, LevelInfo& lv, std::string& err) {
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot open " + path; return false; }
    lv.file = path;
    LevelDef& d = lv.def;
    std::memset(&d, 0, sizeof(d));
    d.maxClocks = 2000;
    d.startDir = DIR_RIGHT;
    d.goal = GOAL_AT_EXIT;
    d.starBlocks = 999;
    d.starClocks = 9999;

    auto lines = SplitLines(text);
    bool haveMap = false, haveRobot = false;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        std::string t = Trim(line);
        if (t.empty() || t[0] == '#') continue;          // 註解（地圖列會在 map: 裡整批讀掉）
        size_t colon = t.find(':');
        if (colon == std::string::npos) continue;
        std::string key = Lower(Trim(t.substr(0, colon)));
        std::string val = Trim(t.substr(colon + 1));
        size_t hash = val.find(" #");                    // 行尾註解
        if (hash != std::string::npos && key != "text" && key != "hint") val = Trim(val.substr(0, hash));
        auto words = SplitWords(val);
        char where[64];
        std::snprintf(where, sizeof where, " (line %d)", (int)i + 1);

        if (key == "title") lv.title = val;
        else if (key == "text") lv.text = lv.text.empty() ? val : lv.text + " " + val;
        else if (key == "hint") lv.hints.push_back(val);
        else if (key == "new") {
            for (auto& w : words) { if (!AllowItem(lv, w, err)) return false; lv.newItems.push_back(w); }
        }
        else if (key == "goal") {
            d.goal = 0;
            for (auto& w : words) {
                std::string g = Lower(w);
                if (g == "exit") d.goal |= GOAL_AT_EXIT;
                else if (g == "bits") d.goal |= GOAL_ALL_BITS;
                else if (g == "packets") d.goal |= GOAL_ALL_PACKETS;
                else if (g == "output") d.goal |= GOAL_ALL_OUTPUT;
                else { err = "Unknown goal '" + w + "'" + where; return false; }
            }
        }
        else if (key == "dir") {
            int dir = ParseDir(val);
            if (dir < 0) { err = "Bad dir" + std::string(where); return false; }
            d.startDir = (uint8_t)dir;
        }
        else if (key == "maxclocks" || key == "battery" || key == "maxblocks") {
            int v;
            if (!ParseNumber(val, v) || v < 0 || v > 65535) { err = "Bad number for " + key + where; return false; }
            if (key == "maxclocks") d.maxClocks = (uint16_t)v;
            else if (key == "battery") { d.lbattery = (uint16_t)v; d.lflags |= LF_BATTERY; }
            else lv.maxBlocks = v;
        }
        else if (key == "stars") {
            int b, c;
            if (words.size() != 2 || !ParseNumber(words[0], b) || !ParseNumber(words[1], c)) {
                err = "stars: needs <blocks> <clocks>" + std::string(where); return false;
            }
            d.starBlocks = (uint16_t)b; d.starClocks = (uint16_t)c;
        }
        else if (key == "input" || key == "output") {
            int16_t* arr = key == "input" ? d.inputs : d.outputs;
            uint8_t& n = key == "input" ? d.ninputs : d.noutputs;
            n = 0;
            for (auto& w : words) {
                int v;
                if (!ParseNumber(w, v) || n >= MAX_IO) { err = "Bad " + key + where; return false; }
                arr[n++] = (int16_t)v;
            }
        }
        else if (key == "lock" && !words.empty() && Lower(words[0]) == "random") {
            // lock: random xor 0F0Fh shl 2  →  密碼 = (鎖值 XOR 0F0Fh) SHL 2
            static const char* ops[] = { "xor", "and", "or", "add", "sub", "shl", "shr", "rol", "ror" };
            lv.lockRandom = true;
            lv.lockOps.clear();
            if (words.size() % 2 != 1) { err = "lock: random needs <op> <number> pairs" + std::string(where); return false; }
            for (size_t i = 1; i < words.size(); i += 2) {
                std::string op = Lower(words[i]);
                int v;
                bool known = false;
                for (const char* k : ops) if (op == k) known = true;
                if (!known || !ParseNumber(words[i + 1], v)) {
                    err = "lock: bad operation '" + words[i] + " " + words[i + 1] + "'" + where; return false;
                }
                lv.lockOps.push_back({ op, v });
            }
            RollLock(lv, d, 1);         // 先給一組固定值，畫面一開始就有東西
        }
        else if (key == "lock") {
            int a, b;
            if (words.size() != 2 || !ParseNumber(words[0], a) || !ParseNumber(words[1], b)) {
                err = "lock: needs <lock value> <correct key>, or random <op> <number> ..." + std::string(where); return false;
            }
            d.lockValue = (uint16_t)a; d.unlockKey = (uint16_t)b;
        }
        else if (key == "flags") {
            for (auto& w : words) {
                std::string f = Lower(w);
                if (f == "hidden") d.lflags |= LF_HIDDEN;
                else if (f == "battery") d.lflags |= LF_BATTERY;
                else { err = "Unknown flag '" + w + "'" + where; return false; }
            }
        }
        else if (key == "map" || key == "params") {
            bool isMap = key == "map";
            for (int y = 0; y < MAP_H; y++) {
                size_t li = i + 1 + y;
                if (li >= lines.size()) { err = key + ": needs " + std::to_string(MAP_H) + " rows"; return false; }
                const std::string& row = lines[li];
                for (int x = 0; x < MAP_W; x++) {
                    char c = x < (int)row.size() ? row[x] : '#';
                    int cell = y * MAP_W + x;
                    if (isMap) {
                        int tile = TileFromChar(c);
                        if (tile < 0) {
                            err = std::string("Unknown map char '") + c + "' at row " + std::to_string(y) +
                                  " col " + std::to_string(x);
                            return false;
                        }
                        d.lmap[cell] = (uint8_t)tile;
                        if (c == '@') { d.startX = (uint8_t)x; d.startY = (uint8_t)y; haveRobot = true; }
                        if ((c == 'X' || c == 'Y') && d.nenemies < MAX_ENEMIES) {
                            Enemy& e = d.lenemies[d.nenemies++];
                            e.ex = (uint8_t)x; e.ey = (uint8_t)y; e.ealive = 1;
                            e.edir = c == 'X' ? DIR_RIGHT : DIR_DOWN;
                        }
                    } else if (std::isxdigit((unsigned char)c)) {
                        int v = std::isdigit((unsigned char)c) ? c - '0' : std::tolower(c) - 'a' + 10;
                        d.lmap[cell] = (uint8_t)((d.lmap[cell] & 0x0F) | (v << 4));
                    }
                }
            }
            if (isMap) haveMap = true;
            i += MAP_H;
        }
        else { err = "Unknown key '" + key + "'" + where; return false; }
    }
    if (!haveMap)   { err = "Missing map:"; return false; }
    if (!haveRobot) { err = "Map has no robot '@'"; return false; }
    return true;
}

bool LoadAllLevels(const std::string& dir, std::vector<LevelInfo>& out, std::string& err) {
    out.clear();
    LevelInfo acc;      // 累積的開放清單
    for (int n = 0; n < LEVEL_COUNT; n++) {
        char path[512];
        std::snprintf(path, sizeof path, "%s/level%02d.txt", dir.c_str(), n);
        LevelInfo lv;
        lv.number = n;
        lv.allowedOps = acc.allowedOps;
        lv.allowedBuiltins = acc.allowedBuiltins;
        lv.allowData = acc.allowData;
        lv.allowProc = acc.allowProc;
        std::string e;
        if (!LoadLevelFile(path, lv, e)) { err = std::string(path) + ": " + e; return false; }
        acc.allowedOps = lv.allowedOps;
        acc.allowedBuiltins = lv.allowedBuiltins;
        acc.allowData = lv.allowData;
        acc.allowProc = lv.allowProc;
        out.push_back(lv);
    }
    return true;
}

std::string CheckAllowed(const LevelInfo& lv, const Program& p, int& errorBlock) {
    errorBlock = -1;
    if (!p.data.empty() && !lv.allowData) return ".data variables are not available yet";
    int blocks = 0;
    for (size_t i = 0; i < p.code.size(); i++) {
        const Insn& in = p.code[i].insn;
        if (in.op == OP_PROC && !lv.allowProc && i != 0) {
            // 第一個 PROC（main）永遠可以用；其他 PROC 要等開放
            errorBlock = (int)i;
            return "Writing your own PROC is not available yet";
        }
        if (in.op < OP_FIRST_REAL) continue;
        blocks++;
        if (!lv.allowedOps.count(in.op)) {
            errorBlock = (int)i;
            return "'" + p.code[i].mnemonic + "' is not available in this level";
        }
        if (in.op == OP_CALL) {
            if (in.dst.kind == OPK_BUILTIN && !lv.allowedBuiltins.count(in.dst.val)) {
                errorBlock = (int)i;
                return std::string("call ") + BuiltinName(in.dst.val) + " is not available yet";
            }
            if (in.dst.kind == OPK_LABEL && !lv.allowProc) {
                errorBlock = (int)i;
                return "Calling your own PROC is not available yet";
            }
        }
    }
    if (lv.maxBlocks > 0 && blocks > lv.maxBlocks)
        return "This level allows at most " + std::to_string(lv.maxBlocks) + " instruction blocks";
    return "";
}

// ---------------------------------------------------------------- 進度
bool LoadProgress(const std::string& path, Progress& out) {
    out = Progress{};
    std::string text;
    if (!ReadTextFile(path, text)) return false;
    for (auto& line : SplitLines(text)) {
        int n, s, b, c;
        if (std::sscanf(line.c_str(), "%d %d %d %d", &n, &s, &b, &c) == 4 && n >= 0 && n < LEVEL_COUNT)
            out.rec[n] = { s, b, c };
    }
    return true;
}

bool SaveProgress(const std::string& path, const Progress& p) {
    std::string s = "# level stars bestBlocks bestClocks\n";
    for (int i = 0; i < LEVEL_COUNT; i++) {
        char line[64];
        std::snprintf(line, sizeof line, "%d %d %d %d\n", i, p.rec[i].stars, p.rec[i].bestBlocks, p.rec[i].bestClocks);
        s += line;
    }
    return WriteTextFile(path, s);
}

bool IsUnlocked(const Progress& p, int index) {
    if (p.unlockAll || index <= 1) return true;        // 教學關跳過也可以直接玩第 1 關
    return index > 0 && index < LEVEL_COUNT && p.rec[index - 1].stars > 0;
}

int TotalStars(const Progress& p) {
    int t = 0;
    for (auto& r : p.rec) t += r.stars;
    return t;
}

void RecordWin(Progress& p, int index, int stars, int blocks, int clocks) {
    LevelRecord& r = p.rec[index];
    if (stars > r.stars) r.stars = stars;
    if (r.bestBlocks == 0 || blocks < r.bestBlocks) r.bestBlocks = blocks;
    if (r.bestClocks == 0 || clocks < r.bestClocks) r.bestClocks = clocks;
}

std::string SavePath(int number) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "saves/level%02d.asm", number);
    return buf;
}

std::string SolutionPath(int number) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "solutions/level%02d.asm", number);
    return buf;
}

// ---------------------------------------------------------------- 隨機鎖值
void RollLock(const LevelInfo& lv, LevelDef& d, uint32_t seed) {
    if (!lv.lockRandom) return;
    // 簡單的整數雜湊（不同 seed 差很多），不用 <random> 也能在每台電腦得到一樣的結果
    uint32_t x = seed * 2654435761u;
    x ^= x >> 16; x *= 0x45d9f3bu; x ^= x >> 16;
    uint16_t v = (uint16_t)x;
    d.lockValue = v;
    for (auto& [op, n] : lv.lockOps) {
        unsigned s = (unsigned)n & 15;
        if      (op == "xor") v ^= (uint16_t)n;
        else if (op == "and") v &= (uint16_t)n;
        else if (op == "or")  v |= (uint16_t)n;
        else if (op == "add") v = (uint16_t)(v + n);
        else if (op == "sub") v = (uint16_t)(v - n);
        else if (op == "shl") v = (uint16_t)(n >= 16 ? 0 : v << n);
        else if (op == "shr") v = (uint16_t)(n >= 16 ? 0 : v >> n);
        else if (op == "rol") v = (uint16_t)((v << s) | (v >> ((16 - s) & 15)));
        else if (op == "ror") v = (uint16_t)((v >> s) | (v << ((16 - s) & 15)));
    }
    d.unlockKey = v;
}
