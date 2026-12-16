// =============================================================================
//  mapdata.cpp — 世界地圖的資料部分：讀檔和檢查、連線和解鎖、找路（不用 raylib，CoreTest 也會用）
//  畫面在 worldmap.cpp
// =============================================================================
#include "worldmap.h"
#include "util.h"
#include <algorithm>
#include <cstdio>
#include <queue>
#include <set>

static bool IsCopperChar(char c) { return c == '-' || c == '|' || c == '+'; }
static bool IsEmptyChar(char c) { return c == '.' || c == ' '; }

int WorldMap::NodeAt(int x, int y) const {
    if (x < 0 || y < 0 || x >= w || y >= h) return -1;
    for (int i = 0; i < (int)nodes.size(); i++)
        if (nodes[i].x == x && nodes[i].y == y) return i;
    return -1;
}

bool WorldMap::Copper(int x, int y) const {
    if (x < 0 || y < 0 || y >= (int)rows.size() || x >= (int)rows[y].size()) return false;
    return IsCopperChar(rows[y][x]);
}

static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };

// ---------------------------------------------------------------- 讀檔和檢查
bool LoadWorldMap(const std::string& path, const LevelSet& set, WorldMap& m, std::string& err) {
    m = WorldMap{};
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot open " + path; return false; }
    auto lines = SplitLines(text);
    struct Def { int kind; std::vector<std::string> args; int line; };
    std::vector<std::pair<char, Def>> defs;
    char startCh = 0;
    bool haveMap = false;
    auto seriesIndex = [&](const std::string& id) {
        for (int i = 0; i < (int)set.series.size(); i++) if (set.series[i].id == id) return i;
        return -1;
    };
    for (size_t i = 0; i < lines.size(); i++) {
        std::string where = " (" + path + " line " + std::to_string(i + 1) + ")";
        std::string t = Trim(lines[i]);
        if (t.empty() || t[0] == '#') continue;
        size_t colon = t.find(':');
        if (colon == std::string::npos) { err = "Expected key: value" + where; return false; }
        std::string key = Lower(Trim(t.substr(0, colon)));
        auto words = SplitWords(Trim(t.substr(colon + 1)));
        if (key == "map") {
            for (size_t k = i + 1; k < lines.size(); k++) {
                std::string row = lines[k];
                while (!row.empty() && (row.back() == '\r' || row.back() == ' ')) row.pop_back();
                m.rows.push_back(row);
            }
            while (!m.rows.empty() && m.rows.back().empty()) m.rows.pop_back();
            haveMap = true;
            break;
        }
        if (key == "start") {
            if (words.size() != 1 || words[0].size() != 1) { err = "start: needs one map character" + where; return false; }
            startCh = words[0][0];
            continue;
        }
        int kind = key == "node" ? MN_LEVEL : key == "junction" ? MN_JUNCTION : key == "soon" ? MN_SOON
                 : key == "gate" ? MN_GATE : -1;
        if (kind < 0) { err = "Unknown key '" + key + "'" + where; return false; }
        if (words.empty() || words[0].size() != 1) { err = key + ": needs a map character first" + where; return false; }
        char c = words[0][0];
        if (IsCopperChar(c) || IsEmptyChar(c) || c == '#') { err = std::string("'") + c + "' is used for the board, pick another character" + where; return false; }
        for (auto& d : defs) if (d.first == c) { err = std::string("Character '") + c + "' is defined twice" + where; return false; }
        Def d{ kind, std::vector<std::string>(words.begin() + 1, words.end()), (int)i + 1 };
        if (kind == MN_LEVEL && d.args.size() != 1) { err = "node: needs <char> <level id>" + where; return false; }
        if (kind == MN_SOON && d.args.size() != 1) { err = "soon: needs <char> <series>" + where; return false; }
        if (kind == MN_GATE && d.args.empty()) { err = "gate: needs <char> <series...>" + where; return false; }
        if (kind == MN_JUNCTION && !d.args.empty()) { err = "junction: needs only a character" + where; return false; }
        defs.push_back({ c, d });
    }
    if (!haveMap || m.rows.empty()) { err = path + ": missing map:"; return false; }
    m.h = (int)m.rows.size();
    for (auto& r : m.rows) m.w = std::max(m.w, (int)r.size());

    // 地圖上的每個字元
    std::set<char> placed;
    for (int y = 0; y < m.h; y++)
        for (int x = 0; x < (int)m.rows[y].size(); x++) {
            char c = m.rows[y][x];
            if (IsEmptyChar(c) || IsCopperChar(c)) continue;
            std::string at = " at row " + std::to_string(y) + " col " + std::to_string(x) + " of " + path;
            const Def* d = nullptr;
            for (auto& dd : defs) if (dd.first == c) d = &dd.second;
            if (!d) { err = std::string("Map character '") + c + "' is not defined (node:, junction:, soon: or gate:)" + at; return false; }
            if (!placed.insert(c).second) { err = std::string("Map character '") + c + "' appears twice" + at; return false; }
            MapNode n;
            n.ch = c; n.kind = d->kind; n.x = x; n.y = y;
            std::string line = " (" + path + " line " + std::to_string(d->line) + ")";
            if (d->kind == MN_LEVEL) {
                n.level = set.Find(d->args[0]);
                if (n.level < 0 || set.levels[n.level].id != d->args[0]) { err = "node: level '" + d->args[0] + "' is not in series.txt" + line; return false; }
                n.series = set.levels[n.level].series;
            } else if (d->kind == MN_SOON) {
                n.series = seriesIndex(d->args[0]);
                if (n.series < 0) { err = "soon: series '" + d->args[0] + "' does not exist" + line; return false; }
            } else if (d->kind == MN_GATE) {
                for (auto& s : d->args) {
                    int si = seriesIndex(s);
                    if (si < 0) { err = "gate: series '" + s + "' does not exist" + line; return false; }
                    n.gate.push_back(si);
                }
            }
            m.nodes.push_back(n);
        }
    for (auto& d : defs)
        if (!placed.count(d.first)) { err = std::string("'") + d.first + "' is defined but not drawn on the map (" + path + " line " + std::to_string(d.second.line) + ")"; return false; }

    // 每關恰好一個節點
    m.levelNode.assign(set.levels.size(), -1);
    for (int i = 0; i < (int)m.nodes.size(); i++) {
        if (m.nodes[i].kind != MN_LEVEL) continue;
        int lv = m.nodes[i].level;
        if (m.levelNode[lv] >= 0) { err = path + ": level " + set.levels[lv].id + " is on the map twice"; return false; }
        m.levelNode[lv] = i;
    }
    for (int i = 0; i < (int)set.levels.size(); i++)
        if (m.levelNode[i] < 0 && !set.levels[i].custom) { err = path + ": level " + set.levels[i].id + " is not on the map (add a node: for it)"; return false; }

    // start
    for (int i = 0; i < (int)m.nodes.size(); i++) if (m.nodes[i].ch == startCh) m.start = i;
    if (m.start < 0) { err = path + ": start: is missing or not on the map"; return false; }

    // 銅線：從每個節點往四個方向沿著銅線走（BFS，不穿過別的節點），走到的節點就是鄰居
    m.cellEdges.assign((size_t)m.w * m.h, {});
    std::set<std::pair<int, int>> seen;
    for (int a = 0; a < (int)m.nodes.size(); a++) {
        const MapNode& na = m.nodes[a];
        std::vector<int> prev((size_t)m.w * m.h, -2);
        std::queue<int> q;
        auto push = [&](int x, int y, int from) {
            int k = y * m.w + x;
            if (prev[k] != -2) return;
            prev[k] = from;
            q.push(k);
        };
        prev[na.y * m.w + na.x] = -1;
        for (int d = 0; d < 4; d++) {
            int x = na.x + DX[d], y = na.y + DY[d];
            if (m.Copper(x, y)) push(x, y, na.y * m.w + na.x);
            else {                                           // 兩個節點直接相鄰（中間沒有銅線）
                int b = m.NodeAt(x, y);
                if (b >= 0 && !seen.count({ std::min(a, b), std::max(a, b) })) {
                    seen.insert({ std::min(a, b), std::max(a, b) });
                    MapEdge e; e.a = a; e.b = b;
                    m.edges.push_back(e);
                }
            }
        }
        while (!q.empty()) {
            int k = q.front(); q.pop();
            int x = k % m.w, y = k / m.w;
            for (int d = 0; d < 4; d++) {
                int nx = x + DX[d], ny = y + DY[d];
                if (m.Copper(nx, ny)) { push(nx, ny, k); continue; }
                int b = m.NodeAt(nx, ny);
                if (b < 0 || b == a) continue;
                if (seen.count({ std::min(a, b), std::max(a, b) })) continue;
                seen.insert({ std::min(a, b), std::max(a, b) });
                MapEdge e; e.a = a; e.b = b;
                for (int c = k; c != -1 && prev[c] != -1; c = prev[c]) e.cells.push_back({ c % m.w, c / m.w });
                std::reverse(e.cells.begin(), e.cells.end());
                m.edges.push_back(e);
            }
        }
    }
    // 銅線顏色和每一格屬於哪些銅線
    auto nodeColor = [&](int n) -> std::pair<bool, unsigned> {   // <是不是主幹, 顏色>
        const MapNode& nd = m.nodes[n];
        if (nd.series < 0) return { true, set.series[0].color };
        return { set.series[nd.series].after.empty(), set.series[nd.series].color };
    };
    for (int e = 0; e < (int)m.edges.size(); e++) {
        MapEdge& ed = m.edges[e];
        auto ca = nodeColor(ed.a), cb = nodeColor(ed.b);
        ed.color = !ca.first ? ca.second : !cb.first ? cb.second : ca.second;
        m.nodes[ed.a].edges.push_back(e);
        m.nodes[ed.b].edges.push_back(e);
        for (auto& c : ed.cells) m.cellEdges[(size_t)c.second * m.w + c.first].push_back(e);
    }
    // 每個節點都要能從起點走到；每一格銅線都要接到節點
    std::vector<bool> reach(m.nodes.size(), false);
    std::vector<int> stack = { m.start };
    reach[m.start] = true;
    while (!stack.empty()) {
        int n = stack.back(); stack.pop_back();
        for (int e : m.nodes[n].edges) {
            int o = m.edges[e].a == n ? m.edges[e].b : m.edges[e].a;
            if (!reach[o]) { reach[o] = true; stack.push_back(o); }
        }
    }
    for (int i = 0; i < (int)m.nodes.size(); i++)
        if (!reach[i]) {
            err = path + ": '" + std::string(1, m.nodes[i].ch) + "' at row " + std::to_string(m.nodes[i].y) + " col " +
                  std::to_string(m.nodes[i].x) + " cannot be reached from start along the copper lines";
            return false;
        }
    for (int y = 0; y < m.h; y++)
        for (int x = 0; x < m.w; x++)
            if (m.Copper(x, y) && m.cellEdges[(size_t)y * m.w + x].empty()) {
                err = path + ": copper at row " + std::to_string(y) + " col " + std::to_string(x) + " does not connect two nodes";
                return false;
            }
    return true;
}

// ---------------------------------------------------------------- 連線和解鎖
MapState ComputeMapState(const WorldMap& m, const LevelSet& set, const Progress& p) {
    MapState s;
    size_t n = m.nodes.size();
    s.open.assign(n, false);
    s.lit.assign(m.edges.size(), false);
    std::vector<bool> powered(n, false);       // 能把旁邊的節點打開：破了的關卡、起點、開放的分歧點和門
    auto cleared = [&](int i) { return m.nodes[i].kind == MN_LEVEL && p.Stars(set.levels[m.nodes[i].level].id) > 0; };
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < n; i++) {
            const MapNode& nd = m.nodes[i];
            bool open = p.unlockAll || (int)i == m.start;
            if (!open && nd.kind == MN_GATE) {
                open = true;
                for (int si : nd.gate) if (!SeriesCleared(p, set, si)) open = false;
            } else if (!open) {
                for (int e : nd.edges) {
                    int o = m.edges[e].a == (int)i ? m.edges[e].b : m.edges[e].a;
                    if (powered[o]) open = true;
                }
            }
            bool pw = open && ((int)i == m.start || nd.kind == MN_JUNCTION || nd.kind == MN_GATE || cleared((int)i) || p.unlockAll);
            if (open != s.open[i] || pw != powered[i]) { s.open[i] = open; powered[i] = pw; changed = true; }
        }
    }
    for (size_t e = 0; e < m.edges.size(); e++) s.lit[e] = s.open[m.edges[e].a] && s.open[m.edges[e].b];
    return s;
}

bool MapWalkable(const WorldMap& m, const MapState& s, int x, int y) {
    int n = m.NodeAt(x, y);
    if (n >= 0) return s.open[n];
    if (!m.Copper(x, y)) return false;
    for (int e : m.cellEdges[(size_t)y * m.w + x]) if (s.lit[e]) return true;
    return false;
}

std::vector<std::pair<int, int>> MapPath(const WorldMap& m, const MapState& s, int fx, int fy, int tx, int ty) {
    std::vector<std::pair<int, int>> out;
    if (fx == tx && fy == ty) return out;
    if (!MapWalkable(m, s, tx, ty)) return out;
    std::vector<int> prev((size_t)m.w * m.h, -2);
    std::queue<int> q;
    prev[(size_t)fy * m.w + fx] = -1;
    q.push(fy * m.w + fx);
    while (!q.empty()) {
        int k = q.front(); q.pop();
        int x = k % m.w, y = k / m.w;
        if (x == tx && y == ty) break;
        // 走在節點上只能經過開放的節點；銅線格子只能走通電的
        for (int d = 0; d < 4; d++) {
            int nx = x + DX[d], ny = y + DY[d];
            if (nx < 0 || ny < 0 || nx >= m.w || ny >= m.h) continue;
            int nk = ny * m.w + nx;
            if (prev[nk] != -2 || !MapWalkable(m, s, nx, ny)) continue;
            prev[nk] = k;
            q.push(nk);
        }
    }
    int k = ty * m.w + tx;
    if (prev[k] == -2) return out;
    for (; prev[k] != -1; k = prev[k]) out.push_back({ k % m.w, k / m.w });
    std::reverse(out.begin(), out.end());
    return out;
}

bool IsUnlockedOnMap(const WorldMap& m, const LevelSet& set, const Progress& p, int level) {
    if (level < 0 || level >= (int)m.levelNode.size()) return false;
    if (m.levelNode[level] < 0) return set.levels[level].custom;     // 自訂關卡不在地圖上，一直開放
    return ComputeMapState(m, set, p).open[m.levelNode[level]];
}

