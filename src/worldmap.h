// =============================================================================
//  worldmap.h — 世界地圖（取代選關畫面）：讀 levels/map.txt、算連線和解鎖、畫面
//  格式見 levels/README.md 的「世界地圖 map.txt」，設計見 docs/系列分支計畫.md 第 5 節
// =============================================================================
#pragma once
#include "level.h"
#include <string>
#include <vector>
#include <utility>

enum MapNodeKind { MN_LEVEL, MN_JUNCTION, MN_SOON, MN_GATE };

struct MapNode {
    char ch = 0;
    int kind = MN_LEVEL;
    int x = 0, y = 0;
    int level = -1;                     // MN_LEVEL：LevelSet::levels 的 index
    int series = -1;                    // MN_LEVEL / MN_SOON：所屬系列
    std::vector<int> gate;              // MN_GATE：要先破完的系列
    std::vector<int> edges;             // 連到這個節點的銅線（WorldMap::edges 的 index）
};

// 兩個相鄰節點之間的一段銅線（中間不經過別的節點）
struct MapEdge {
    int a = -1, b = -1;                 // 兩端的節點
    std::vector<std::pair<int, int>> cells;   // 銅線格子，從 a 往 b 排（不含兩端節點）
    unsigned color = 0x4FD1FF;          // 「不是主幹」那一端的系列色；兩端都是主幹就用主幹色
};

struct WorldMap {
    int w = 0, h = 0;
    std::vector<std::string> rows;
    std::vector<MapNode> nodes;
    std::vector<MapEdge> edges;
    int start = -1;                     // start: 的節點
    std::vector<int> levelNode;         // 關卡 index → 節點 index
    std::vector<std::vector<int>> cellEdges;   // 每一格（y * w + x）屬於哪些銅線
    int NodeAt(int x, int y) const;     // 那一格的節點；沒有回傳 -1
    bool Copper(int x, int y) const;    // 那一格是銅線
};

// 讀地圖並檢查：每個 series.txt 的關卡恰好出現一次、node: 的關卡存在、字元沒有重複、
// start: 存在、每個節點都能從起點沿銅線走到
bool LoadWorldMap(const std::string& path, const LevelSet& set, WorldMap& out, std::string& err);

// 依進度算出哪些節點開放、哪些銅線通電
struct MapState {
    std::vector<bool> open;             // 每個節點
    std::vector<bool> lit;              // 每段銅線：兩端都開放才亮
};
MapState ComputeMapState(const WorldMap& m, const LevelSet& set, const Progress& p);
bool MapWalkable(const WorldMap& m, const MapState& s, int x, int y);
// 沿著能走的格子找最短路徑（不含起點）；走不到回傳空的
std::vector<std::pair<int, int>> MapPath(const WorldMap& m, const MapState& s, int fx, int fy, int tx, int ty);

// ---------------------------------------------------------------- 畫面
struct MapView {
    bool inited = false;
    int cx = -1, cy = -1;               // CodeBot 站的格子
    float px = 0, py = 0;               // 畫的位置（格子座標，走路時在兩格之間）
    std::vector<std::pair<int, int>> path;   // 還要走的格子
    bool zoom = false;                  // M：縮小看全圖
    float camX = 0, camY = 0;
    std::vector<bool> litPrev;          // 上次看到的通電狀態（用來播「通電」動畫）
    std::vector<float> anim;            // 每段銅線的動畫進度（< 0 = 沒有在播）
    std::vector<int> animFrom;          // 動畫從哪一端開始（節點 index）
    bool sync = true;                   // 下一幀把 CodeBot 放到 progress.at（剛從關卡回來）
};

struct App;
// 畫世界地圖並處理走路、進關（側邊欄、F2、Esc 由 main.cpp 處理）；menuBlocks = 側邊欄開著，不處理輸入
void DrawWorldMap(App& a, bool menuBlocks);
// 進關卡時呼叫：把 CodeBot 的位置記成那一關的節點
void MapOnEnterLevel(App& a, int level);
