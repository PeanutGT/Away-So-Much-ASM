// =============================================================================
//  reference.cpp — 讀 levels/reference.txt
// =============================================================================
#include "reference.h"
#include "util.h"

std::string RefKey(const std::string& name) {
    std::string k = Lower(Trim(name));
    if (!k.empty() && k[0] == '.') k.erase(0, 1);      // .data 和 data 是同一條
    return k;
}

const RefEntry* Reference::Find(const std::string& name) const {
    auto it = entries.find(RefKey(name));
    if (it == entries.end()) return nullptr;
    if (!it->second.alias.empty()) {
        auto to = entries.find(RefKey(it->second.alias));
        return to == entries.end() ? nullptr : &to->second;
    }
    return &it->second;
}

bool LoadReference(const std::string& path, Reference& out, std::string& err) {
    out = Reference{};
    std::string text;
    if (!ReadTextFile(path, text)) { err = "Cannot read " + path; return false; }
    auto lines = SplitLines(text);
    RefEntry* cur = nullptr;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string raw = lines[i];
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        std::string t = Trim(raw);
        std::string where = " (" + path + " line " + std::to_string(i + 1) + ")";
        if (t.empty() || t[0] == '#') continue;
        if (t[0] == '[') {
            if (t.back() != ']' || t.size() < 3) { err = "Expected [name]" + where; return false; }
            std::string name = Trim(t.substr(1, t.size() - 2));
            std::string key = RefKey(name);
            if (out.entries.count(key)) { err = "Duplicate entry [" + name + "]" + where; return false; }
            cur = &out.entries[key];
            cur->name = name;
            cur->line = (int)i + 1;
            continue;
        }
        size_t colon = raw.find(':');
        if (colon == std::string::npos) { err = "Expected key: value" + where; return false; }
        if (!cur) { err = "Text before the first [name]" + where; return false; }
        std::string key = Lower(Trim(raw.substr(0, colon)));
        std::string val = raw.substr(colon + 1);
        if (key == "example") {
            // 冒號後面空一格是格式，其他空白是程式的縮排，要留著
            if (!val.empty() && val[0] == ' ') val.erase(0, 1);
            while (!val.empty() && val.back() == ' ') val.pop_back();
            cur->example.push_back(val);
            continue;
        }
        val = Trim(val);
        if (key == "kind") cur->kind = Lower(val);
        else if (key == "syntax") cur->syntax = val;
        else if (key == "short") cur->brief = val;
        else if (key == "text") cur->text.push_back(val);
        else if (key == "see") for (auto& w : SplitWords(val)) cur->see.push_back(w);
        else if (key == "alias") cur->alias = val;
        else { err = "Unknown key '" + key + "'" + where; return false; }
    }
    if (out.entries.empty()) { err = "No entries in " + path; return false; }
    return true;
}

std::string ExampleProgram(const RefEntry& e, int* lineOffset) {
    std::string body;
    bool hasProc = false;
    for (const auto& l : e.example) {
        body += l + "\n";
        auto w = SplitWords(Lower(l));
        if (w.size() >= 2 && w[1] == "proc") hasProc = true;
    }
    if (lineOffset) *lineOffset = hasProc ? 0 : 1;
    return hasProc ? body : "main PROC\n" + body + "main ENDP\n";
}
