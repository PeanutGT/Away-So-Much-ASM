// paths.cpp — 找專案根目錄（用寬字元 API，路徑有中文也沒問題）
// 注意：windows.h 跟 raylib.h 會衝突，所以只在這個檔案 include
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string>

static bool HasLevels(const std::wstring& dir) {
    DWORD a = GetFileAttributesW((dir + L"/levels").c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

int ChangeToProjectRoot() {
    if (HasLevels(L".")) return 0;
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring dir = buf;
    for (int i = 0; i < 5; i++) {
        size_t slash = dir.find_last_of(L"/\\");
        if (slash == std::wstring::npos) break;
        dir = dir.substr(0, slash);
        if (HasLevels(dir)) { SetCurrentDirectoryW(dir.c_str()); return 0; }
    }
    return -1;
}
