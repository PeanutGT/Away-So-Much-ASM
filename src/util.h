// util.h — 小工具：字串處理、數字解析、讀檔
#pragma once
#include <string>
#include <vector>
#include <cctype>
#include <fstream>
#include <filesystem>
#include <system_error>
#include <sstream>

inline std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) b++;
    while (e > b && std::isspace((unsigned char)s[e - 1])) e--;
    return s.substr(b, e - b);
}

inline std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

inline std::string Upper(std::string s) {
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

inline bool StartsWithWord(const std::string& lowerText, const char* word, std::string* rest) {
    size_t n = std::char_traits<char>::length(word);
    if (lowerText.compare(0, n, word) != 0) return false;
    if (lowerText.size() > n && !std::isspace((unsigned char)lowerText[n])) return false;
    if (rest) *rest = lowerText.substr(n);
    return true;
}

// 用空白切開
inline std::vector<std::string> SplitWords(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string w;
    while (in >> w) out.push_back(w);
    return out;
}

inline bool IsIdentStart(char c) { return std::isalpha((unsigned char)c) || c == '_' || c == '@' || c == '$' || c == '?'; }
inline bool IsIdentChar(char c) { return IsIdentStart(c) || std::isdigit((unsigned char)c); }

inline bool IsIdentifier(const std::string& s) {
    if (s.empty() || !IsIdentStart(s[0])) return false;
    for (char c : s) if (!IsIdentChar(c)) return false;
    return true;
}

// MASM 風格的數字：123、-5、0F0Fh、1010b、'A'；也接受 0x1F
inline bool ParseNumber(const std::string& text, int& value) {
    std::string s = Lower(Trim(text));
    if (s.empty()) return false;
    bool neg = false;
    if (s[0] == '-' || s[0] == '+') { neg = s[0] == '-'; s = Trim(s.substr(1)); }
    if (s.empty()) return false;
    long v = 0;
    if (s.size() == 3 && (s[0] == '\'' || s[0] == '"') && s[2] == s[0]) {
        v = (unsigned char)text[text.find(s[0]) + 1];
    } else if (s.size() > 2 && s[0] == '0' && s[1] == 'x') {
        for (size_t i = 2; i < s.size(); i++) {
            if (!std::isxdigit((unsigned char)s[i])) return false;
            v = v * 16 + (std::isdigit((unsigned char)s[i]) ? s[i] - '0' : s[i] - 'a' + 10);
            if (v > 0xFFFFF) return false;
        }
    } else {
        if (!std::isdigit((unsigned char)s[0])) return false;
        int base = 10;
        std::string digits = s;
        char suffix = s.back();
        if (suffix == 'h') { base = 16; digits.pop_back(); }
        else if (suffix == 'b' && s.find_first_not_of("01b") == std::string::npos) { base = 2; digits.pop_back(); }
        else if (suffix == 'd') { digits.pop_back(); }
        else if (suffix == 'o' || suffix == 'q') { base = 8; digits.pop_back(); }
        if (digits.empty()) return false;
        for (char c : digits) {
            int d;
            if (std::isdigit((unsigned char)c)) d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else return false;
            if (d >= base) return false;
            v = v * base + d;
            if (v > 0xFFFFF) return false;
        }
    }
    value = (int)(neg ? -v : v);
    return true;
}

inline bool ReadTextFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF)
        out.erase(0, 3);   // 去掉 UTF-8 BOM
    return true;
}

// 寫檔；資料夾不存在會先建（saves/dev/adder.asm）
inline bool WriteTextFile(const std::string& path, const std::string& text) {
    std::error_code ec;
    auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << text;
    return (bool)f;
}

// 搬檔案（目的地的資料夾不存在會先建）
inline bool MoveFileTo(const std::string& from, const std::string& to) {
    std::error_code ec;
    auto parent = std::filesystem::path(to).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    std::filesystem::rename(from, to, ec);
    return !ec;
}

inline std::vector<std::string> SplitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : text) {
        if (c == '\n') { if (!cur.empty() && cur.back() == '\r') cur.pop_back(); lines.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) { if (cur.back() == '\r') cur.pop_back(); lines.push_back(cur); }
    return lines;
}

// 從 bin\Debug 之類的地方執行時，往上找到有 levels 資料夾的專案根目錄並切換過去（paths.cpp）
int ChangeToProjectRoot();
