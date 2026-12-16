// =============================================================================
//  lang.cpp — 繁體中文介面（見 lang.h）
//
//  assets/lang/zh-TW.txt：一行一句，「English => 中文」。# 開頭是註解。
//  英文要跟畫面上畫的字串一模一樣（整句比對），所以只翻固定的字串；組出來的字串（數字、檔名）維持英文。
//  字型：系統內建的 Noto Sans TC（Windows 10 以後都有），只載入翻譯表裡用到的字，啟動很快。
// =============================================================================
#define LANG_NO_MACRO
#include "lang.h"
#include "util.h"
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace ui {
namespace {

const char* const LANG_PATH = "assets/lang/zh-TW.txt";
const char* const SETTINGS_PATH = "saves/settings.txt";
const char* const FONT_PATHS[] = {
    "assets/fonts/zh.ttf",                          // 想換字型（例如像素中文字型）就放這裡
    "C:/Windows/Fonts/NotoSansTC-VF.ttf",
};

std::unordered_map<std::string, std::string> s_table;
Font s_small{}, s_big{};                            // 小字（<= 24px）和大字標題各一份，縮放比較清楚
bool s_fontOk = false, s_want = false;

std::string Strip(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

void LoadTable() {
    std::string text;
    if (!ReadTextFile(LANG_PATH, text)) return;
    for (auto& line : SplitLines(text)) {
        std::string t = Strip(line);
        if (t.empty() || t[0] == '#') continue;
        size_t k = t.find(" => ");
        if (k == std::string::npos) continue;
        std::string en = Strip(t.substr(0, k)), zh = Strip(t.substr(k + 4));
        if (!en.empty() && !zh.empty()) s_table[en] = zh;
    }
}

void LoadFonts() {
    // 要載入的字：ASCII + 翻譯表裡所有的字
    std::vector<int> cps;
    for (int c = 32; c < 127; c++) cps.push_back(c);
    std::unordered_map<int, bool> seen;
    for (auto& kv : s_table) {
        int n = 0;
        int* list = LoadCodepoints(kv.second.c_str(), &n);
        for (int i = 0; i < n; i++)
            if (list[i] >= 127 && !seen[list[i]]) { seen[list[i]] = true; cps.push_back(list[i]); }
        UnloadCodepoints(list);
    }
    for (const char* p : FONT_PATHS) {
        if (!FileExists(p)) continue;
        s_small = LoadFontEx(p, 24, cps.data(), (int)cps.size());
        s_big = LoadFontEx(p, 48, cps.data(), (int)cps.size());
        if (s_small.texture.id != 0 && s_big.texture.id != 0 && s_small.glyphCount > 95) {
            SetTextureFilter(s_small.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureFilter(s_big.texture, TEXTURE_FILTER_BILINEAR);
            s_fontOk = true;
            return;
        }
        if (s_small.texture.id != 0) UnloadFont(s_small);
        if (s_big.texture.id != 0) UnloadFont(s_big);
        s_small = s_big = Font{};
    }
}

void SaveSetting() {
    std::string text, out;
    if (ReadTextFile(SETTINGS_PATH, text))
        for (auto& line : SplitLines(text))
            if (!Strip(line).empty() && Strip(line).rfind("lang ", 0) != 0) out += Strip(line) + "\n";
    out += s_want ? "lang zh\n" : "lang en\n";
    std::filesystem::create_directories("saves");
    WriteTextFile(SETTINGS_PATH, out);
}

const Font& FontFor(int size) { return size <= 24 ? s_small : s_big; }

}  // namespace

void InitLang() {
    std::string text;
    if (ReadTextFile(SETTINGS_PATH, text))
        for (auto& line : SplitLines(text)) if (Strip(line) == "lang zh") s_want = true;
    LoadTable();
    if (!s_table.empty()) LoadFonts();
}

void CloseLang() {
    if (!s_fontOk) return;
    UnloadFont(s_small);
    UnloadFont(s_big);
    s_fontOk = false;
}

bool ZhAvailable() { return s_fontOk && !s_table.empty(); }
bool ZhOn() { return s_want && ZhAvailable(); }
void SetZh(bool on, bool save) { s_want = on; if (save) SaveSetting(); }

const char* Tr(const char* en) {
    if (!ZhOn() || !en) return en;
    auto it = s_table.find(en);
    return it == s_table.end() ? en : it->second.c_str();
}
std::string Tr(const std::string& en) { return Tr(en.c_str()); }

bool HasWide(const std::string& s) {
    for (unsigned char c : s) if (c >= 0x80) return true;
    return false;
}

void DrawTextT(const char* text, int x, int y, int size, Color c) {
    const char* t = Tr(text);
    if (!s_fontOk || !HasWide(t)) { DrawText(t, x, y, size, c); return; }
    // 中文字型比 raylib 的像素字高一點：往上提一點，讓中英文的行對齊
    DrawTextEx(FontFor(size), t, { (float)x, (float)y - size * 0.12f }, (float)size, 1.0f, c);
}

int MeasureTextT(const char* text, int size) {
    const char* t = Tr(text);
    if (!s_fontOk || !HasWide(t)) return MeasureText(t, size);
    return (int)MeasureTextEx(FontFor(size), t, (float)size, 1.0f).x;
}

}  // namespace ui
