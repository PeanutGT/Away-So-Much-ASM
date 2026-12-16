// lang.h — 介面語言（英文 / 繁體中文）
//
//  中文模式時，所有 DrawText / MeasureText 都會先查 assets/lang/zh-TW.txt 的翻譯表（整句比對），
//  有翻譯就換成中文；字串裡有中文就用系統的 Noto Sans TC 畫（C:\Windows\Fonts\NotoSansTC-VF.ttf）。
//  找不到字型就維持英文，遊戲照常。
//  做法：下面兩個巨集把 raylib 的 DrawText / MeasureText 換成 ui::DrawTextT / ui::MeasureTextT，
//  所以任何 include ui.h 或 game.h 的檔案都不用改呼叫的地方。lang.cpp 自己要用原本的，先定義 LANG_NO_MACRO。
#pragma once
#include "raylib.h"
#include <string>

namespace ui {
void InitLang();                                    // InitWindow 之後呼叫：讀設定、翻譯表、載入字型
void CloseLang();
bool ZhOn();                                        // 中文介面開著（而且字型載入成功）
bool ZhAvailable();                                 // 有字型和翻譯表，可以切中文
void SetZh(bool on, bool save = true);              // 切換；save = 寫進 saves/settings.txt（截圖模式不寫）
const char* Tr(const char* en);                     // 中文模式有翻譯就回傳中文，不然回傳原字串
std::string Tr(const std::string& en);
bool HasWide(const std::string& s);                 // 有非 ASCII 字元（要用中文字型畫）
void DrawTextT(const char* text, int x, int y, int size, Color c);
int MeasureTextT(const char* text, int size);
}

#ifndef LANG_NO_MACRO
#define DrawText(...) ui::DrawTextT(__VA_ARGS__)          // 可變參數：引數裡有 { r, g, b, a } 也沒關係
#define MeasureText(...) ui::MeasureTextT(__VA_ARGS__)
#endif
