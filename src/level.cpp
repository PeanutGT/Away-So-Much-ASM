// =============================================================================
//  level.cpp — 關卡檔讀取、指令開放檢查、進度存檔
// =============================================================================
#include "level.h"
#include "util.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <algorithm>
#include <filesystem>
#include <ctime>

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
    case 'H': return T_DOOR | MMIO_COLOR;               // 記憶體映射的門：跟著 WORD [0380h]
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

int MapCharTile(char c) { return TileFromChar(c); }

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
    if (l == "endp" || l == "offset" || l == "ptr" || l == "type" || l == "lengthof" || l == "sizeof" ||
        l == "dup" || l == "addressing" || l == "index")
        return true;                             // 只是顯示用的名稱（語法，不用開放）
    if (l == "rep") return true;                 // REP 前綴：跟著字串指令（stosw、scasw…）一起開放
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
    if (l == "dup" || l == "addressing" || l == "index") return lv.allowData;   // 陣列語法：有 .data 就能用
    if (l == "rep") {                                                       // 有任何字串指令就能用
        for (int op : { OP_MOVS, OP_CMPS, OP_SCAS, OP_STOS, OP_LODS }) if (lv.allowedOps.count(op)) return true;
        return false;
    }
    int op = LookupMnemonic(l);
    if (op >= 0) return lv.allowedOps.count(op) > 0;
    int bi = LookupBuiltin(l);
    if (bi >= 0) return lv.allowedBuiltins.count(bi) > 0;
    return false;
}

// ban: 的名稱：跟 new: 一樣的寫法（指令、別名、機器人程序、data、proc），但不能是 all 或只是語法的名稱
static bool BanItemValid(const std::string& item) {
    std::string l = Lower(item);
    if (l == "data" || l == ".data" || l == "proc") return true;
    return LookupMnemonic(l) >= 0 || LookupBuiltin(l) >= 0;
}

bool IsBannedIn(const LevelInfo& lv, const std::string& name) {
    std::string l = Lower(name);
    int op = LookupMnemonic(l), bi = LookupBuiltin(l);
    for (const auto& b : lv.banned) {
        std::string lb = Lower(b);
        if (lb == ".data") lb = "data";
        if ((l == "data" || l == ".data") && lb == "data") return true;
        if (l == "proc" && lb == "proc") return true;
        if (op >= 0 && LookupMnemonic(lb) == op) return true;
        if (bi >= 0 && LookupBuiltin(lb) == bi) return true;
    }
    return false;
}

// 地圖區塊在這一行結束嗎：空行，或下一個 key: 行（地圖字元裡沒有冒號）
static bool IsBlockEnd(const std::string& line) {
    std::string t = Trim(line);
    if (t.empty()) return true;
    size_t k = 0;
    while (k < t.size() && std::isalpha((unsigned char)t[k])) k++;
    if (k == 0) return false;
    while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) k++;
    return k < t.size() && t[k] == ':';
}

// ---------------------------------------------------------------- 裝飾圖清單 assets/deco/deco.txt
//   # 字元  檔名               寬 高（格）  說明
//   C       main/chip.png       2 2          晶片
static std::map<char, DecoDef> s_deco;
static std::string s_decoErr;
static bool s_decoLoaded = false;

static void LoadDecoCatalog() {
    s_decoLoaded = true;
    std::string text;
    const char* path = "assets/deco/deco.txt";
    if (!ReadTextFile(path, text)) return;                  // 還沒有裝飾圖
    auto lines = SplitLines(text);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string t = Trim(lines[i]);
        if (t.empty() || t[0] == '#') continue;
        auto w = SplitWords(t);
        std::string where = std::string(" (") + path + " line " + std::to_string(i + 1) + ")";
        DecoDef d;
        if (w.size() < 4 || w[0].size() != 1 || !ParseNumber(w[2], d.w) || !ParseNumber(w[3], d.h)) {
            s_decoErr = "Expected: <char> <file> <width> <height> [note]" + where; return;
        }
        d.ch = w[0][0];
        if (d.ch == '.' || d.ch == '_' || d.ch == '#' || !std::isalnum((unsigned char)d.ch)) {
            s_decoErr = std::string("Deco char must be a letter or digit, not '") + d.ch + "'" + where; return;
        }
        if (d.w < 1 || d.h < 1 || d.w > MAP_MAX_W || d.h > MAP_MAX_H) { s_decoErr = "Bad deco size" + where; return; }
        if (s_deco.count(d.ch)) { s_decoErr = std::string("Deco char '") + d.ch + "' is defined twice" + where; return; }
        d.file = w[1];
        for (size_t k = 4; k < w.size(); k++) d.note += (k > 4 ? " " : "") + w[k];
        s_deco[d.ch] = d;
    }
}

const std::map<char, DecoDef>& DecoCatalog() { if (!s_decoLoaded) LoadDecoCatalog(); return s_deco; }
const std::string& DecoCatalogError() { if (!s_decoLoaded) LoadDecoCatalog(); return s_decoErr; }

// deco: 的規則：_ 和裝飾只能放在牆上；一張裝飾蓋到的格子都要是牆、不能超出地圖、不能跟別的重疊
static bool CheckDeco(const LevelInfo& lv, std::string& err) {
    const LevelDef& d = lv.def;
    if (!DecoCatalogError().empty()) { err = DecoCatalogError(); return false; }
    const auto& cat = DecoCatalog();
    std::vector<char> used(MAP_CELLS, 0);                   // 被哪個字元蓋住了
    auto at = [](int x, int y) { return "(" + std::to_string(x) + "," + std::to_string(y) + ")"; };
    for (int y = 0; y < d.mapH; y++)
        for (int x = 0; x < d.mapW; x++) {
            char c = lv.deco[y * MAP_STRIDE + x];
            if (c == '.') continue;
            int w = 1, h = 1;
            if (c != '_') {
                auto it = cat.find(c);
                if (it == cat.end()) { err = std::string("deco: '") + c + "' at " + at(x, y) + " is not in assets/deco/deco.txt"; return false; }
                w = it->second.w; h = it->second.h;
            }
            if (x + w > d.mapW || y + h > d.mapH) {
                err = std::string("deco: '") + c + "' at " + at(x, y) + " is " + std::to_string(w) + "x" + std::to_string(h) + " and goes outside the map";
                return false;
            }
            for (int yy = y; yy < y + h; yy++)
                for (int xx = x; xx < x + w; xx++) {
                    int cell = yy * MAP_STRIDE + xx;
                    if ((d.lmap[cell] & TILE_TYPE_MASK) != T_WALL) {
                        err = std::string("deco: '") + c + "' at " + at(x, y) + " covers " + at(xx, yy) + ", which is not a wall '#'";
                        return false;
                    }
                    if (used[cell]) {
                        err = std::string("deco: '") + c + "' at " + at(x, y) + " overlaps '" + used[cell] + "' at " + at(xx, yy);
                        return false;
                    }
                    used[cell] = c;
                }
        }
    return true;
}

// map: / variant: 的地圖列填進 d（大小、lmap、起點、病毒）。lineBase = 第一列在檔案的第幾行（錯誤訊息用）
static bool FillMap(LevelDef& d, const std::vector<std::string>& rows, int lineBase, const std::string& key,
                    std::string& err) {
    int h = (int)rows.size(), w = 0;
    for (auto& r : rows) w = std::max(w, (int)r.size());
    if (h == 0) { err = key + ": needs at least one row (line " + std::to_string(lineBase - 1) + ")"; return false; }
    for (int y = 0; y < h; y++)
        if ((int)rows[y].size() > MAP_MAX_W) {
            err = key + ": row is " + std::to_string(rows[y].size()) + " wide, max " + std::to_string(MAP_MAX_W) +
                  " (line " + std::to_string(lineBase + y) + ")";
            return false;
        }
    if (h > MAP_MAX_H) {
        err = key + ": " + std::to_string(h) + " rows, max " + std::to_string(MAP_MAX_H) +
              " (line " + std::to_string(lineBase + MAP_MAX_H) + ")";
        return false;
    }
    d.mapW = (uint8_t)w; d.mapH = (uint8_t)h;
    std::memset(d.lmap, T_WALL, sizeof d.lmap);     // 實際大小以外、比較短的行後面都是牆
    d.nenemies = 0;
    std::memset(d.lenemies, 0, sizeof d.lenemies);
    bool haveRobot = false;
    for (int y = 0; y < h; y++) {
        const std::string& row = rows[y];
        for (int x = 0; x < (int)row.size(); x++) {
            char c = row[x];
            int tile = TileFromChar(c);
            if (tile < 0) {
                err = std::string("Unknown map char '") + c + "' at row " + std::to_string(y) +
                      " col " + std::to_string(x) + " (line " + std::to_string(lineBase + y) + ")";
                return false;
            }
            d.lmap[y * MAP_STRIDE + x] = (uint8_t)tile;
            if (c == '@') { d.startX = (uint8_t)x; d.startY = (uint8_t)y; haveRobot = true; }
            if ((c == 'X' || c == 'Y') && d.nenemies < MAX_ENEMIES) {
                Enemy& e = d.lenemies[d.nenemies++];
                e.ex = (uint8_t)x; e.ey = (uint8_t)y; e.ealive = 1;
                e.edir = c == 'X' ? DIR_RIGHT : DIR_DOWN;
            }
        }
    }
    if (!haveRobot) { err = key + ": map has no robot '@' (line " + std::to_string(lineBase) + ")"; return false; }
    return true;
}

bool ReadLevelText(const std::string& path, LevelText& out, std::string& err) {
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot open " + path; return false; }
    out = LevelText{};
    auto lines = SplitLines(text);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string t = Trim(lines[i]);
        if (t.empty() || t[0] == '#') continue;
        size_t colon = t.find(':');
        if (colon == std::string::npos) continue;
        std::string key = Lower(Trim(t.substr(0, colon)));
        std::string val = Trim(t.substr(colon + 1));
        if (key == "variant") {                         // 其他地圖：整塊跳過（新關卡才會有，沒有基準檔）
            size_t li = i + 1;
            while (li < lines.size() && !IsBlockEnd(lines[li])) li++;
            i = li - 1;
            continue;
        }
        if (key == "map" || key == "params" || key == "deco") {
            std::vector<std::string>& rows = key == "map" ? out.map : key == "params" ? out.params : out.deco;
            rows.clear();
            size_t li = i + 1;
            while (li < lines.size() && !IsBlockEnd(lines[li])) rows.push_back(lines[li++]);
            i = li - 1;
            continue;
        }
        size_t hash = val.find(" #");                    // 行尾註解（跟 LoadLevelFile 一樣）
        if (hash != std::string::npos && key != "text" && key != "hint") val = Trim(val.substr(0, hash));
        out.fields.push_back({ key, val });
        out.fieldLines.push_back((int)i + 1);
    }
    return true;
}

bool LoadLevelFile(const std::string& path, LevelInfo& lv, std::string& err) {
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot open " + path; return false; }
    lv.file = path;
    lv.deco.clear();
    lv.starter.clear();
    lv.variants.clear();
    std::vector<std::pair<int, std::vector<std::string>>> variantRows;   // variant: 的地圖列（最後才處理）
    std::vector<std::vector<int16_t>> variantOut;       // voutput:：第 k 張 variant 自己的輸出（空 = 用 output:）
    std::vector<std::vector<int16_t>> variantIn;        // vinput:：第 k 張 variant 自己的輸入
    std::vector<bool> variantHasIn;                     // 有寫 vinput:（可以是空的 = 這組沒有輸入）
    std::vector<std::vector<int16_t>> variantMem;       // vmem:：第 k 張 variant 自己的 goal: mem 答案
    lv.variantsSameMap = false;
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
        if (colon == std::string::npos) {
            // 多半是地圖區塊中間的空行把區塊提早結束了，後面的列被當成沒用的行（以前會默默忽略）
            err = "Line " + std::to_string(i + 1) + " has no 'key:' - a blank line ends map:/params:/deco:/variant:, so rows after it are lost";
            return false;
        }
        std::string key = Lower(Trim(t.substr(0, colon)));
        std::string val = Trim(t.substr(colon + 1));
        size_t hash = val.find(" #");                    // 行尾註解
        if (hash != std::string::npos && key != "text" && key != "hint") val = Trim(val.substr(0, hash));
        auto words = SplitWords(val);
        char where[64];
        std::snprintf(where, sizeof where, " (line %d)", (int)i + 1);

        if (key == "code") {
            // 起始程式：一行一個 code:，冒號後面的一個空白拿掉，其他照原樣（縮排、; 註解都保留）
            std::string raw = line.substr(line.find(':') + 1);
            if (!raw.empty() && raw[0] == ' ') raw.erase(0, 1);
            while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '\r')) raw.pop_back();
            lv.starter += raw + "\n";
            continue;
        }
        if (key == "title") lv.title = val;
        else if (key == "text") lv.text = lv.text.empty() ? val : lv.text + " " + val;
        else if (key == "log") lv.log = lv.log.empty() ? val : lv.log + " " + val;
        else if (key == "hint") lv.hints.push_back(val);
        else if (key == "new") {
            for (auto& w : words) { if (!AllowItem(lv, w, err)) return false; lv.newItems.push_back(w); }
        }
        else if (key == "ban") {
            for (auto& w : words) {
                if (!BanItemValid(w)) { err = "Unknown name in 'ban:': " + w + where; return false; }
                lv.banned.push_back(w);
            }
        }
        else if (key == "badge") {
            std::string kind = words.empty() ? "" : Lower(words[0]);
            Badge b;
            b.kind = kind;
            if ((kind == "blocks" || kind == "clocks") && words.size() >= 3) {
                if (!ParseNumber(words[1], b.n) || b.n <= 0) { err = "badge: " + kind + " needs a number above 0" + std::string(where); return false; }
            } else if (kind == "without" && words.size() >= 3) {
                if (!BanItemValid(words[1])) { err = "Unknown name in 'badge: without': " + words[1] + where; return false; }
                b.item = words[1];
            } else { err = std::string("badge: needs 'blocks <n> <name>', 'clocks <n> <name>' or 'without <item> <name>'") + where; return false; }
            for (size_t k = 2; k < words.size(); k++) b.name += (b.name.empty() ? "" : " ") + words[k];
            if (lv.badges.size() >= 8) { err = std::string("At most 8 badge: lines") + where; return false; }
            lv.badges.push_back(b);
        }
        else if (key == "goal") {
            d.goal = 0;
            for (auto& w : words) {
                std::string g = Lower(w);
                if (g == "exit") d.goal |= GOAL_AT_EXIT;
                else if (g == "bits") d.goal |= GOAL_ALL_BITS;
                else if (g == "packets") d.goal |= GOAL_ALL_PACKETS;
                else if (g == "output") d.goal |= GOAL_ALL_OUTPUT;
                else if (g == "mem") d.goal |= GOAL_MEM;
                else { err = "Unknown goal '" + w + "'" + where; return false; }
            }
        }
        else if (key == "dir") {
            int dir = ParseDir(val);
            if (dir < 0) { err = "Bad dir" + std::string(where); return false; }
            d.startDir = (uint8_t)dir;
        }
        else if (key == "irq") {                        // irq: <n>：每 n 個時脈跳到玩家的 Interrupt PROC
            int v;
            if (!ParseNumber(val, v) || v < 2 || v > 1000) { err = "irq: needs a number of clocks (2-1000)" + std::string(where); return false; }
            d.irqEvery = (uint16_t)v;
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
        else if (key == "memgoal" || key == "vmem") {   // memgoal: <位址> <值…>；vmem: <值…>（接在 variant: 後面）
            std::vector<int16_t> vals;
            size_t first = key == "memgoal" ? 1 : 0;
            if (key == "vmem" && variantRows.empty()) { err = "vmem: must come after a variant:" + std::string(where); return false; }
            for (size_t k = first; k < words.size(); k++) {
                int v;
                if (!ParseNumber(words[k], v) || (int)vals.size() >= MAX_IO) { err = "Bad " + key + std::string(where); return false; }
                vals.push_back((int16_t)v);
            }
            if (vals.empty()) { err = key + ": needs values" + std::string(where); return false; }
            if (key == "vmem") { variantMem.back() = vals; continue; }
            int addr;
            if (words.empty() || !ParseNumber(words[0], addr) || addr < 0 || addr % 2 || addr + 2 * (int)vals.size() > MEM_SIZE - 64) {
                err = "memgoal: needs an even address and values that fit below the stack" + std::string(where); return false;
            }
            d.memAddr = (uint16_t)addr;
            d.nmem = (uint8_t)vals.size();
            for (size_t k = 0; k < vals.size(); k++) d.memWant[k] = vals[k];
        }
        else if (key == "voutput") {                    // 接在 variant: 後面，只換那一張地圖的輸出
            if (variantRows.empty()) { err = "voutput: must come after a variant:" + std::string(where); return false; }
            std::vector<int16_t>& out = variantOut.back();
            out.clear();
            for (auto& w : words) {
                int v;
                if (!ParseNumber(w, v) || (int)out.size() >= MAX_IO) { err = "Bad voutput" + std::string(where); return false; }
                out.push_back((int16_t)v);
            }
        }
        else if (key == "vinput") {                     // 接在 variant: 後面，只換那一張地圖的輸入
            if (variantRows.empty()) { err = "vinput: must come after a variant:" + std::string(where); return false; }
            std::vector<int16_t>& in = variantIn.back();
            in.clear();
            variantHasIn.back() = true;
            for (auto& w : words) {
                int v;
                if (!ParseNumber(w, v) || (int)in.size() >= MAX_IO) { err = "Bad vinput" + std::string(where); return false; }
                in.push_back((int16_t)v);
            }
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
                else if (f == "scandx") d.lflags |= LF_SCAN_DX;
                else { err = "Unknown flag '" + w + "'" + where; return false; }
            }
        }
        else if (key == "deco") {
            // 跟 map: 一樣大（比較短的行、沒寫到的地方當 .）
            if (!haveMap) { err = "deco: must come after map:" + std::string(where); return false; }
            std::vector<std::string> rows;
            size_t li = i + 1;
            while (li < lines.size() && !IsBlockEnd(lines[li])) rows.push_back(lines[li++]);
            int w = 0;
            for (auto& r : rows) w = std::max(w, (int)r.size());
            if (w > d.mapW || (int)rows.size() > d.mapH) {
                err = "deco: is " + std::to_string(w) + "x" + std::to_string(rows.size()) + ", bigger than map: " +
                      std::to_string(d.mapW) + "x" + std::to_string(d.mapH) + std::string(where);
                return false;
            }
            lv.deco.assign(MAP_CELLS, '.');
            for (int y = 0; y < (int)rows.size(); y++)
                for (int x = 0; x < (int)rows[y].size(); x++)
                    if (rows[y][x] != ' ') lv.deco[y * MAP_STRIDE + x] = rows[y][x];
            i = li - 1;
        }
        else if (key == "variant") {
            if (!haveMap) { err = "variant: must come after map:" + std::string(where); return false; }
            std::vector<std::string> rows;
            size_t li = i + 1;
            while (li < lines.size() && !IsBlockEnd(lines[li])) rows.push_back(lines[li++]);
            variantRows.push_back({ (int)i + 2, rows });
            variantOut.emplace_back();
            variantIn.emplace_back();
            variantHasIn.push_back(false);
            variantMem.emplace_back();
            i = li - 1;
        }
        else if (key == "map" || key == "params") {
            // 地圖區塊：一直讀到空行、下一個 key: 行或檔案結尾。
            // 地圖列常常是 # 開頭，所以這裡面不能把 # 開頭的行當註解。
            bool isMap = key == "map";
            if (!isMap && !haveMap) { err = "params: must come after map:" + std::string(where); return false; }
            std::vector<std::string> rows;
            size_t li = i + 1;
            while (li < lines.size() && !IsBlockEnd(lines[li])) rows.push_back(lines[li++]);
            if (isMap) {
                if (!FillMap(d, rows, (int)i + 2, key, err)) return false;
                haveRobot = true;
            } else {
                int h = (int)rows.size(), w = 0;
                for (auto& r : rows) w = std::max(w, (int)r.size());
                if (w > d.mapW || h > d.mapH) {
                    err = "params: is " + std::to_string(w) + "x" + std::to_string(h) + ", bigger than map: " +
                          std::to_string(d.mapW) + "x" + std::to_string(d.mapH) + std::string(where);
                    return false;
                }
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < (int)rows[y].size(); x++) {
                        char c = rows[y][x];
                        if (!std::isxdigit((unsigned char)c)) continue;
                        int cell = y * MAP_STRIDE + x;
                        int v = std::isdigit((unsigned char)c) ? c - '0' : std::tolower(c) - 'a' + 10;
                        d.lmap[cell] = (uint8_t)((d.lmap[cell] & 0x0F) | (v << 4));
                    }
            }
            if (isMap) haveMap = true;
            i = li - 1;
        }
        else { err = "Unknown key '" + key + "'" + where; return false; }
    }
    if (!haveMap)   { err = "Missing map:"; return false; }
    if ((d.goal & GOAL_MEM) && d.nmem == 0) { err = "goal: mem needs memgoal: <address> <values>"; return false; }
    for (int c = 0; c < MAP_CELLS; c++)
        if (d.lmap[c] == (T_SWITCH | MMIO_COLOR)) { err = "Switch color F is reserved for memory-mapped doors (H)"; return false; }
    if (!haveRobot) { err = "Map has no robot '@'"; return false; }
    if (!lv.deco.empty() && !CheckDeco(lv, err)) return false;
    if (!variantRows.empty()) {
        lv.variants.push_back(d);                       // 第 0 張 = map:
        lv.variantsSameMap = true;
        for (size_t k = 0; k < variantRows.size(); k++) {
            auto& [line, rows] = variantRows[k];
            LevelDef v = d;                             // 其他欄位（電量、鎖…）都一樣，只換地圖和輸入、輸出
            if (rows.empty()) {                         // 沒有地圖列：地圖跟 map: 一樣，只換測資
                if (!variantHasIn[k] && variantOut[k].empty() && variantMem[k].empty()) {
                    err = "variant: (line " + std::to_string(line - 1) + ") has no map rows, so it needs vinput: or voutput:";
                    return false;
                }
            } else {
                lv.variantsSameMap = false;
                if (!FillMap(v, rows, line, "variant", err)) return false;
            }
            const bool same = v.mapW == d.mapW && v.mapH == d.mapH;
            if (!lv.deco.empty()) {                     // deco: 是畫在牆上的，變體的牆要跟 map: 一模一樣
                bool ok = same;
                for (int c = 0; ok && c < MAP_CELLS; c++) ok = (v.lmap[c] & 0x0F) == T_WALL ? (d.lmap[c] & 0x0F) == T_WALL : (d.lmap[c] & 0x0F) != T_WALL;
                if (!ok) { err = "variant: must have the same size and walls as map: when deco: is used (line " + std::to_string(line) + ")"; return false; }
            }
            if (same)                                   // 同樣大小：params:（門、傳送門配對）沿用 map: 的
                for (int c = 0; c < MAP_CELLS; c++) {   // 輸送帶的方向也放在高 4 位元，變體自己寫的不能蓋掉
                    uint8_t t = v.lmap[c] & 0x0F;
                    if ((t == T_DOOR || t == T_DOOR_OPEN || t == T_SWITCH || t == T_PORTAL) && (v.lmap[c] & 0xF0) == 0)
                        v.lmap[c] = (uint8_t)(t | (d.lmap[c] & 0xF0));
                }
            if (!variantMem[k].empty()) {
                v.nmem = (uint8_t)variantMem[k].size();
                for (size_t j = 0; j < variantMem[k].size(); j++) v.memWant[j] = variantMem[k][j];
            }
            if (!variantOut[k].empty()) {
                v.noutputs = (uint8_t)variantOut[k].size();
                for (size_t j = 0; j < variantOut[k].size(); j++) v.outputs[j] = variantOut[k][j];
            }
            if (variantHasIn[k]) {
                std::memset(v.inputs, 0, sizeof v.inputs);
                v.ninputs = (uint8_t)variantIn[k].size();
                for (size_t j = 0; j < variantIn[k].size(); j++) v.inputs[j] = variantIn[k][j];
            }
            lv.variants.push_back(v);
        }
    }
    return true;
}

// ---------------------------------------------------------------- 系列清單
static void ApplyItems(LevelInfo& dst, const std::vector<std::string>& items) {
    std::string unused;
    for (const auto& item : items) AllowItem(dst, item, unused);   // 讀關卡檔時已經檢查過名稱
}

int LevelSet::Find(const std::string& key) const {
    for (int i = 0; i < (int)levels.size(); i++)
        if (levels[i].id == key || Lower(levels[i].code) == Lower(key)) return i;
    return -1;
}

int LevelSet::StoryCount() const {
    int n = 0;
    for (auto& lv : levels) if (!lv.custom) n++;
    return n;
}

int LevelSet::Next(int index) const {
    if (index < 0 || index >= (int)levels.size()) return -1;
    const SeriesInfo& s = series[levels[index].series];
    // 同一條線的下一關；主幹最後一關的下一關 = 第一條支線的第一關
    for (int k = levels[index].inSeries + 1; k < (int)s.levels.size(); k++)
        if (levels[s.levels[k]].prev == index) return s.levels[k];
    return -1;
}

// series.txt → 系列（還沒讀關卡檔）；levelNames[i] = 第 i 個系列的關卡名稱和所在的線（0 = 主幹）
static bool ParseSeriesList(const std::string& path, std::vector<SeriesInfo>& out,
                            std::vector<std::vector<std::pair<std::string, int>>>& levelNames, std::string& err) {
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot open " + path; return false; }
    auto lines = SplitLines(text);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string t = Trim(lines[i]);
        if (t.empty() || t[0] == '#') continue;
        std::string where = " (" + path + " line " + std::to_string(i + 1) + ")";
        size_t colon = t.find(':');
        if (colon == std::string::npos) { err = "Expected key: value" + where; return false; }
        std::string key = Lower(Trim(t.substr(0, colon)));
        std::string val = Trim(t.substr(colon + 1));
        auto words = SplitWords(val);
        if (key == "series") {
            if (words.size() != 1 || !IsIdentifier(val) || Lower(val) != val) { err = "series: needs one lowercase id" + where; return false; }
            for (auto& s : out) if (s.id == val) { err = "Series '" + val + "' is listed twice" + where; return false; }
            out.push_back({});
            out.back().id = val;
            out.back().lines.push_back("");
            levelNames.push_back({});
            continue;
        }
        if (out.empty()) { err = "Expected series: first" + where; return false; }
        SeriesInfo& s = out.back();
        if (key == "title") s.title = val;
        else if (key == "intro") s.intro = val;
        else if (key == "ending") s.ending = val;
        else if (key == "after") s.after = words;
        else if (key == "hidden") s.hidden = Lower(val) == "yes";
        else if (key == "color") {
            if (val.size() != 6 || val.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                err = "color: needs 6 hex digits like 4FD1FF" + where; return false;
            }
            s.color = (unsigned)std::stoul(val, nullptr, 16);
        }
        else if (key == "levels") {
            if (s.lines.size() > 1) { err = "levels: must come before line:" + where; return false; }
            for (auto& w : words) levelNames.back().push_back({ w, 0 });
        }
        else if (key == "line") {
            // line: <名稱> <關卡…>：從主幹最後一關分出去的支線，指令只繼承主幹和這條線前面的關卡
            if (words.size() < 2 || !IsIdentifier(words[0])) { err = "line: needs a name and at least one level" + where; return false; }
            if (levelNames.back().empty()) { err = "line: needs levels: (the trunk) first" + where; return false; }
            s.lines.push_back(words[0]);
            for (size_t k = 1; k < words.size(); k++) levelNames.back().push_back({ words[k], (int)s.lines.size() - 1 });
        }
        else { err = "Unknown key '" + key + "'" + where; return false; }
    }
    if (out.empty()) { err = "No series in " + path; return false; }
    return true;
}

// levels/custom/*.txt：玩家自己做的關卡。一個系列 custom（不在 series.txt、不在世界地圖上），
// 檔名排序；能用所有故事關卡開放過的指令。壞掉的檔案跳過，錯誤放進 out.customErrors
static void LoadCustomLevels(const std::string& dir, LevelSet& out, const std::vector<std::vector<std::string>>& own) {
    std::error_code ec;
    std::string folder = dir + "/custom";
    if (!std::filesystem::is_directory(folder, ec)) return;
    std::vector<std::string> files;
    for (auto& ent : std::filesystem::directory_iterator(folder, ec))
        if (ent.is_regular_file() && ent.path().extension() == ".txt") files.push_back(ent.path().filename().string());
    std::sort(files.begin(), files.end());
    if (files.empty()) return;
    LevelInfo all;
    for (size_t i = 0; i < own.size(); i++) ApplyItems(all, own[i]);
    SeriesInfo s;
    s.id = "custom";
    s.title = "Custom Levels";
    s.color = 0xFF7AC8;
    s.hidden = true;
    s.letter = 'C';
    for (auto& ser : out.series) if (ser.letter == 'C') s.letter = 'X';
    int si = (int)out.series.size(), prev = -1;
    for (auto& f : files) {
        std::string name = f.substr(0, f.size() - 4);
        LevelInfo lv;
        std::string e;
        if (!LoadLevelFile(folder + "/" + f, lv, e)) { out.customErrors.push_back("levels/custom/" + f + ": " + e); continue; }
        lv.id = "custom/" + name;
        lv.custom = true;
        lv.series = si;
        lv.inSeries = (int)s.levels.size();
        lv.prev = prev;
        lv.code = std::string(1, s.letter) + std::to_string(lv.inSeries + 1);
        LevelInfo base = all;
        ApplyItems(base, lv.newItems);
        lv.allowedOps = base.allowedOps;
        lv.allowedBuiltins = base.allowedBuiltins;
        lv.allowData = base.allowData;
        lv.allowProc = base.allowProc;
        prev = (int)out.levels.size();
        s.levels.push_back(prev);
        out.levels.push_back(lv);
    }
    if (!s.levels.empty()) out.series.push_back(s);
}

bool LoadAllLevels(const std::string& dir, LevelSet& out, std::string& err) {
    out = LevelSet{};
    std::string listPath = dir + "/series.txt";
    std::vector<std::vector<std::pair<std::string, int>>> names;
    if (!ParseSeriesList(listPath, out.series, names, err)) return false;
    auto& series = out.series;
    int ns = (int)series.size();
    auto seriesIndex = [&](const std::string& id) {
        for (int i = 0; i < ns; i++) if (series[i].id == id) return i;
        return -1;
    };
    // after: 要存在、不能循環；算出每個系列的所有前置系列（連前置的前置也算）
    std::vector<std::set<int>> ancestors(ns);
    for (int i = 0; i < ns; i++) {
        for (auto& a : series[i].after)
            if (seriesIndex(a) < 0) { err = listPath + ": series '" + series[i].id + "' has after: " + a + ", which does not exist"; return false; }
        std::vector<int> stack;
        for (auto& a : series[i].after) stack.push_back(seriesIndex(a));
        while (!stack.empty()) {
            int k = stack.back(); stack.pop_back();
            if (k == i) { err = listPath + ": after: makes a loop through series '" + series[i].id + "'"; return false; }
            if (!ancestors[i].insert(k).second) continue;
            for (auto& a : series[k].after) stack.push_back(seriesIndex(a));
        }
    }
    // 顯示編號的字母：主幹（第一個沒有 after: 的系列）是 M，其他用 id 的第一個字母
    std::set<char> letters;
    for (int i = 0; i < ns; i++) {
        series[i].letter = series[i].after.empty() && i == 0 ? 'M' : (char)std::toupper((unsigned char)series[i].id[0]);
        if (!letters.insert(series[i].letter).second) {
            err = listPath + ": two series would both use the letter " + std::string(1, series[i].letter) + " for level codes; rename one";
            return false;
        }
    }
    // 讀關卡檔
    std::set<std::string> seen;
    for (int si = 0; si < ns; si++) {
        int lastTrunk = -1, lastInLine = -1, curLine = 0;
        for (int k = 0; k < (int)names[si].size(); k++) {
            std::string id = series[si].id + "/" + names[si][k].first;
            if (!seen.insert(id).second) { err = listPath + ": level " + id + " is listed twice"; return false; }
            std::string path = dir + "/" + id + ".txt";
            LevelInfo lv;
            std::string e;
            if (!LoadLevelFile(path, lv, e)) { err = path + ": " + e; return false; }
            lv.id = id;
            lv.series = si;
            lv.inSeries = k;
            lv.line = names[si][k].second;
            if (lv.line != curLine) { curLine = lv.line; lastInLine = lastTrunk; }
            lv.prev = lastInLine;
            lastInLine = (int)out.levels.size();
            if (lv.line == 0) lastTrunk = lastInLine;
            int num = series[si].letter == 'M' ? k : k + 1;
            lv.code = std::string(1, series[si].letter) + std::to_string(num);
            series[si].levels.push_back((int)out.levels.size());
            out.levels.push_back(lv);
        }
    }
    // 指令開放：前置系列全部的 new: ＋ 同系列前面的 new: ＋ 這一關的 new:
    std::vector<std::vector<std::string>> own(out.levels.size());
    for (size_t i = 0; i < out.levels.size(); i++) own[i] = out.levels[i].newItems;
    //   有 line: 的系列：支線從主幹最後一關的狀態開始，只累積自己這條線的 new:
    //   （所以危險線拿不到運算線開放的指令；--all 會抓到用了別條線指令的解答）
    for (int si = 0; si < ns; si++) {
        LevelInfo trunk;
        for (int a : ancestors[si])
            for (int li : series[a].levels) ApplyItems(trunk, own[li]);
        LevelInfo base = trunk;
        int curLine = 0;
        for (int li : series[si].levels) {
            if (out.levels[li].line != curLine) { curLine = out.levels[li].line; base = trunk; }
            ApplyItems(base, own[li]);
            if (curLine == 0) trunk = base;
            LevelInfo& lv = out.levels[li];
            lv.allowedOps = base.allowedOps;
            lv.allowedBuiltins = base.allowedBuiltins;
            lv.allowData = base.allowData;
            lv.allowProc = base.allowProc;
            // ban:：只拿掉這一關的（硬體故障關卡），後面的關卡照常繼承
            for (const auto& b : lv.banned) {
                std::string where = dir + "/" + lv.id + ".txt: ban: " + b;
                if (!IsAllowedIn(lv, b)) { err = where + " is not available in this level anyway"; return false; }
                for (const auto& n : lv.newItems)
                    if (IsBannedIn(lv, n)) { err = where + " is also in new: of the same level"; return false; }
                std::string l = Lower(b);
                if (l == "data" || l == ".data") { lv.allowData = false; continue; }
                if (l == "proc") { lv.allowProc = false; continue; }
                int op = LookupMnemonic(l);
                if (op >= 0) { lv.allowedOps.erase(op); continue; }
                lv.allowedBuiltins.erase(LookupBuiltin(l));
            }
        }
    }
    if (out.levels.empty()) { err = listPath + ": no levels"; return false; }
    LoadCustomLevels(dir, out, own);
    return true;
}

std::string CheckAllowed(const LevelInfo& lv, const Program& p, int& errorBlock) {
    errorBlock = -1;
    if (!p.data.empty() && !lv.allowData)
        return IsBannedIn(lv, "data") ? ".data variables are broken in this level" : ".data variables are not available yet";
    int blocks = 0;
    for (size_t i = 0; i < p.code.size(); i++) {
        const Insn& in = p.code[i].insn;
        if (in.op == OP_PROC && !lv.allowProc && i != 0) {
            // 第一個 PROC（main）永遠可以用；其他 PROC 要等開放
            errorBlock = (int)i;
            return IsBannedIn(lv, "proc") ? "Writing your own PROC is broken in this level" : "Writing your own PROC is not available yet";
        }
        if (in.op < OP_FIRST_REAL) continue;
        blocks++;
        if (!lv.allowedOps.count(in.op)) {
            errorBlock = (int)i;
            if (IsBannedIn(lv, p.code[i].mnemonic)) return "'" + p.code[i].mnemonic + "' is broken in this level";
            return "'" + p.code[i].mnemonic + "' is not available in this level";
        }
        if (in.op == OP_CALL) {
            if (in.dst.kind == OPK_BUILTIN && !lv.allowedBuiltins.count(in.dst.val)) {
                errorBlock = (int)i;
                if (IsBannedIn(lv, BuiltinName(in.dst.val))) return std::string("call ") + BuiltinName(in.dst.val) + " is broken in this level";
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
// 舊格式（0–15 的關卡編號）→ 新的關卡 id
static const char* OLD_IDS[] = {
    "main/tutorial", "main/boot", "main/long-bus", "main/follow-wall", "user/bit-collector",
    "dev/packet-mover", "dev/adder", "dev/firewall", "earth/encrypted-gate", "earth/reverse",
    "earth/dark-core", "dev/absolute-signal", "dev/signed-ranking", "dev/bit-counter",
    "earth/star-map", "user/sorting-core",
};
constexpr int OLD_COUNT = sizeof(OLD_IDS) / sizeof(OLD_IDS[0]);

std::string OldLevelId(int number) { return number >= 0 && number < OLD_COUNT ? OLD_IDS[number] : ""; }

bool LoadProgress(const std::string& path, const LevelSet& set, Progress& out, std::string* note, bool write) {
    (void)set;
    out = Progress{};
    if (note) note->clear();
    std::string text;
    if (!ReadTextFile(path, text)) return false;
    bool old = false;
    for (auto& raw : SplitLines(text)) {
        std::string line = Trim(raw);
        if (line.empty() || line[0] == '#') continue;
        auto w = SplitWords(line);
        if (w[0] == "seen" && w.size() >= 2) { out.seen.insert(w[1]); continue; }
        if (w[0] == "at" && w.size() >= 3) { out.atX = std::atoi(w[1].c_str()); out.atY = std::atoi(w[2].c_str()); continue; }
        if (w[0] == "badge" && w.size() >= 3) { out.badges[w[1]] |= std::atoi(w[2].c_str()); continue; }
        if (w[0] == "daily" && w.size() >= 2) { out.daily.insert(std::atoi(w[1].c_str())); continue; }
        if (w[0] == "dailypick" && w.size() >= 3) { out.dailyDate = std::atoi(w[1].c_str()); out.dailyId = w[2]; continue; }
        if (w.size() < 4) continue;
        std::string id = w[0];
        int n;
        if (ParseNumber(id, n)) {                       // 舊格式
            if (n < 0 || n >= OLD_COUNT) continue;
            id = OLD_IDS[n];
            old = true;
        }
        out.rec[id] = { std::atoi(w[1].c_str()), std::atoi(w[2].c_str()), std::atoi(w[3].c_str()) };
    }
    if (old && write) {
        // 舊的 saves/levelNN.asm 搬到 saves/<id>.asm（新路徑已經有檔案就不動）
        int moved = 0;
        for (int n = 0; n < OLD_COUNT; n++) {
            char from[64];
            std::snprintf(from, sizeof from, "saves/level%02d.asm", n);
            std::string to = std::string("saves/") + OLD_IDS[n] + ".asm", tmp;
            if (!ReadTextFile(from, tmp) || ReadTextFile(to, tmp)) continue;
            if (MoveFileTo(from, to)) moved++;
        }
        WriteTextFile("saves/progress.old.txt", text);
        SaveProgress(path, out);
        if (note) *note = "Converted old progress (" + std::to_string(moved) + " programs moved, backup in saves/progress.old.txt)";
    } else if (old && note) {
        *note = "Old progress format (shown converted; the game converts the file when it starts)";
    }
    return true;
}

bool SaveProgress(const std::string& path, const Progress& p) {
    std::string s = "# <level id> <stars> <best blocks> <best clocks>; seen <series>; at <x> <y>; badge <level id> <bits>; daily <yyyymmdd>\n";
    for (auto& kv : p.rec) {
        char line[160];
        std::snprintf(line, sizeof line, "%s %d %d %d\n", kv.first.c_str(), kv.second.stars, kv.second.bestBlocks, kv.second.bestClocks);
        s += line;
    }
    for (auto& id : p.seen) s += "seen " + id + "\n";
    for (auto& kv : p.badges) if (kv.second) s += "badge " + kv.first + " " + std::to_string(kv.second) + "\n";
    for (int d : p.daily) s += "daily " + std::to_string(d) + "\n";
    if (p.dailyDate) s += "dailypick " + std::to_string(p.dailyDate) + " " + p.dailyId + "\n";
    if (p.atX >= 0) s += "at " + std::to_string(p.atX) + " " + std::to_string(p.atY) + "\n";
    return WriteTextFile(path, s);
}

bool SeriesCleared(const Progress& p, const LevelSet& set, int series) {
    for (int li : set.series[series].levels) if (p.Stars(set.levels[li].id) == 0) return false;
    return true;
}

bool IsUnlocked(const Progress& p, const LevelSet& set, int index) {
    if (index < 0 || index >= (int)set.levels.size()) return false;
    if (p.unlockAll || set.levels[index].custom) return true;
    if (set.map) return IsUnlockedOnMap(*set.map, set, p, index);
    const LevelInfo& lv = set.levels[index];
    const SeriesInfo& s = set.series[lv.series];
    if (lv.inSeries > 0) {
        if (s.after.empty() && lv.inSeries == 1) return true;  // 主幹第 2 關一開始就開放（教學可以跳過）
        return lv.prev < 0 || p.Stars(set.levels[lv.prev].id) > 0;
    }
    // 前置系列都破完才開。主幹的教學關（沒有 after: 的系列第一關）可以跳過，所以不算在內：
    // 跳過教學、把 M1–M4 破完的玩家也要能開系列
    for (auto& a : s.after)
        for (int k = 0; k < (int)set.series.size(); k++) {
            if (set.series[k].id != a) continue;
            const SeriesInfo& pre = set.series[k];
            for (int j = 0; j < (int)pre.levels.size(); j++) {
                if (pre.after.empty() && j == 0) continue;          // 可以跳過的教學關
                if (p.Stars(set.levels[pre.levels[j]].id) == 0) return false;
            }
        }
    return true;
}

int TotalStars(const Progress& p, const LevelSet& set) {
    int t = 0;
    for (auto& lv : set.levels) if (!lv.custom) t += p.Stars(lv.id);
    return t;
}

void RecordWin(Progress& p, const std::string& id, int stars, int blocks, int clocks) {
    LevelRecord& r = p.rec[id];
    if (stars > r.stars) r.stars = stars;
    if (r.bestBlocks == 0 || blocks < r.bestBlocks) r.bestBlocks = blocks;
    if (r.bestClocks == 0 || clocks < r.bestClocks) r.bestClocks = clocks;
}

std::string SavePath(const LevelInfo& lv) { return "saves/" + lv.id + ".asm"; }
std::string SolutionPath(const LevelInfo& lv) { return "solutions/" + lv.id + ".asm"; }

// ---------------------------------------------------------------- 地圖變體
void ApplyVariant(const LevelInfo& lv, LevelDef& d, int k) {
    if (lv.variants.empty()) return;
    const LevelDef& v = lv.variants[(size_t)k % lv.variants.size()];
    d.mapW = v.mapW; d.mapH = v.mapH;
    std::memcpy(d.lmap, v.lmap, sizeof d.lmap);
    d.startX = v.startX; d.startY = v.startY;
    d.nenemies = v.nenemies;
    d.noutputs = v.noutputs;
    std::memcpy(d.outputs, v.outputs, sizeof d.outputs);
    d.ninputs = v.ninputs;
    std::memcpy(d.inputs, v.inputs, sizeof d.inputs);
    std::memcpy(d.lenemies, v.lenemies, sizeof d.lenemies);
    d.nmem = v.nmem;
    std::memcpy(d.memWant, v.memWant, sizeof d.memWant);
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

// ---------------------------------------------------------------- 輸出錯誤的說明
// WriteInt 出錯時 AX 和 outPos 都還沒動，所以 AX = 寫了什麼、outputs[outPos] = 應該是什麼
std::string OutputFaultDetail() {
    const int pos = g_state.outPos, total = g_level.noutputs;
    if (g_state.fault == FAULT_WRONG_OUTPUT) {
        std::string s = "Output #" + std::to_string(pos + 1) + ": wrote " + std::to_string((int16_t)g_state.regs[R_AX]);
        if (pos < total) return s + ", expected " + std::to_string(g_level.outputs[pos]);
        return s + ", but only " + std::to_string(total) + (total == 1 ? " number is" : " numbers are") + " expected";
    }
    if (g_state.fault == FAULT_GOAL_NOT_MET && (g_level.goal & GOAL_ALL_OUTPUT) && pos < total)
        return "Wrote " + std::to_string(pos) + " of " + std::to_string(total) + (total == 1 ? " number" : " numbers");
    if (g_state.fault == FAULT_GOAL_NOT_MET && (g_level.goal & GOAL_MEM))
        for (int k = 0; k < g_level.nmem; k++) {
            int addr = g_level.memAddr + 2 * k;
            int16_t got = (int16_t)(g_state.mem[addr] | (g_state.mem[addr + 1] << 8));
            if (got != g_level.memWant[k]) {
                char t[96];
                std::snprintf(t, sizeof t, "Memory %04Xh: holds %d, expected %d", addr, got, g_level.memWant[k]);
                return t;
            }
        }
    return "";
}

// ---------------------------------------------------------------- 重玩：徽章、成績碼、每日挑戰
bool ProgramTextUses(const std::string& text, const std::string& item) {
    std::string want = Lower(item);
    std::set<std::string> words;
    int procs = 0;
    bool data = false, brackets = false;
    for (auto& raw : SplitLines(text)) {
        std::string line = raw.substr(0, raw.find(';'));
        if (line.find('[') != std::string::npos) brackets = true;
        std::string cur;
        std::vector<std::string> ws;
        for (char c : line + " ") {
            if (std::isalnum((unsigned char)c) || c == '_' || c == '.') cur += (char)std::tolower((unsigned char)c);
            else { if (!cur.empty()) ws.push_back(cur); cur.clear(); }
        }
        for (auto& w : ws) words.insert(w);
        if (!ws.empty() && ws[0] == ".data") data = true;
        if (ws.size() >= 2 && ws[1] == "proc" && ws[0] != "main") procs++;
    }
    if (want == "data" || want == ".data") return data;
    if (want == "proc") return procs > 0;
    if (want == "addressing" || want == "index") return brackets;
    if (want == "rep") {                                    // REP 前綴的各種寫法都算
        for (const char* r : { "rep", "repe", "repz", "repne", "repnz" }) if (words.count(r)) return true;
        return false;
    }
    // 別名（je / jz）算同一個指令
    int op = LookupMnemonic(want);
    if (op >= 0) {
        for (auto& w : words) if (LookupMnemonic(w) == op) return true;
        return false;
    }
    return words.count(want) > 0;
}

int EarnedBadges(const LevelInfo& lv, const std::string& programText, int blocks, int clocks) {
    int mask = 0;
    for (size_t k = 0; k < lv.badges.size(); k++) {
        const Badge& b = lv.badges[k];
        bool ok = b.kind == "blocks" ? blocks <= b.n
                : b.kind == "clocks" ? clocks <= b.n
                : !ProgramTextUses(programText, b.item);
        if (ok) mask |= 1 << k;
    }
    return mask;
}

std::string BadgeRule(const Badge& b) {
    if (b.kind == "blocks") return "blocks <= " + std::to_string(b.n);
    if (b.kind == "clocks") return "clocks <= " + std::to_string(b.n);
    std::string up = b.item;
    for (auto& c : up) c = (char)std::toupper((unsigned char)c);
    return "no " + up;
}

// 檢查碼：FNV-1a（32 位元）取 16 位元。離線遊戲擋不住刻意造假，只是讓抄錯、手改一個數字的碼看得出來
static unsigned ScoreCheck(const std::string& body) {
    uint32_t h = 2166136261u;
    for (char c : "AwaySoMuch|" + body) { h ^= (unsigned char)c; h *= 16777619u; }
    return (h ^ (h >> 16)) & 0xFFFF;
}

std::string MakeScoreCode(const std::string& id, int blocks, int clocks, int stars, int badges) {
    char body[160];
    std::snprintf(body, sizeof body, "ASM1:%s:%d:%d:%d:%d", id.c_str(), blocks, clocks, stars, badges);
    char full[180];
    std::snprintf(full, sizeof full, "%s:%04X", body, ScoreCheck(body));
    return full;
}

bool ParseScoreCode(const std::string& code, ScoreEntry& out) {
    std::vector<std::string> f;
    std::string cur;
    for (char c : code) { if (c == ':') { f.push_back(cur); cur.clear(); } else cur += c; }
    f.push_back(cur);
    if (f.size() != 7 || f[0] != "ASM1") return false;
    std::string body = code.substr(0, code.rfind(':'));
    char want[8];
    std::snprintf(want, sizeof want, "%04X", ScoreCheck(body));
    if (Lower(f[6]) != Lower(want)) return false;
    out.id = f[1];
    out.blocks = std::atoi(f[2].c_str());
    out.clocks = std::atoi(f[3].c_str());
    out.stars = std::atoi(f[4].c_str());
    out.badges = std::atoi(f[5].c_str());
    return out.blocks > 0 && out.stars >= 1 && out.stars <= 3;
}

std::vector<ScoreEntry> LoadClassScores(const std::string& path, int* bad) {
    std::vector<ScoreEntry> out;
    if (bad) *bad = 0;
    std::string text;
    if (!ReadTextFile(path, text)) return out;
    for (auto& raw : SplitLines(text)) {
        std::string line = Trim(raw);
        if (line.empty() || line[0] == '#') continue;
        auto w = SplitWords(line);
        ScoreEntry e;
        if (w.size() < 2 || !ParseScoreCode(w.back(), e)) { if (bad) (*bad)++; continue; }
        for (size_t k = 0; k + 1 < w.size(); k++) e.name += (e.name.empty() ? "" : " ") + w[k];
        out.push_back(e);
    }
    return out;
}

int TodayDate() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}

int DailyLevel(const LevelSet& set, const Progress& p, int today) {
    std::vector<int> pool;
    for (int i = 0; i < (int)set.levels.size(); i++)
        if (!set.levels[i].custom && p.Stars(set.levels[i].id) > 0) pool.push_back(i);
    if (pool.empty()) return -1;
    uint32_t h = (uint32_t)today * 2654435761u;
    h ^= h >> 15;
    return pool[h % pool.size()];
}

// yyyymmdd 的前一天
static int PrevDate(int d) {
    std::tm tm{};
    tm.tm_year = d / 10000 - 1900; tm.tm_mon = d / 100 % 100 - 1; tm.tm_mday = d % 100 - 1; tm.tm_hour = 12;
    std::mktime(&tm);
    return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}

int DailyStreak(const Progress& p, int today) {
    int d = p.daily.count(today) ? today : PrevDate(today), n = 0;
    while (p.daily.count(d)) { n++; d = PrevDate(d); }
    return n;
}
