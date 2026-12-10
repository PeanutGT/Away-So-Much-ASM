// =============================================================================
//  program.h — 玩家的程式：積木清單 ↔ MASM 文字 ↔ Insn 陣列
//
//  流程：
//    文字（存檔 / 解答檔）──LoadProgramText──▶ Program（積木 + .data 行）
//    Program ──BuildProgram──▶ 每塊積木解析成 Insn（標籤、變數用編號）
//    Program ──UploadProgram──▶ 填進組語的 g_code / g_vars / g_init，呼叫 Core_Assemble
//
//  積木編輯器（editor.cpp）只要改 Program.code / Program.data 的文字，
//  執行前再呼叫一次 BuildProgram + UploadProgram 就好。
// =============================================================================
#pragma once
#include "shared.h"
#include <string>
#include <vector>

// 一塊積木 = 程式區的一行：一條指令、一個標籤、PROC 或 ENDP
struct Block {
    std::string text;          // 積木上的文字，例如 "cmp ax, 5"、"again:"、"main PROC"
    std::string comment;       // 行尾註解（不含分號）
    int  line = 0;             // 在原始文字的第幾行（1 起算）
    bool breakpoint = false;
    // ↓ BuildProgram 填
    Insn insn{};
    std::string mnemonic;      // 小寫指令名稱，例如 "mov"、"jz"；標籤、PROC、ENDP 是空字串
};

// .data 區的一行：一個變數宣告
struct DataLine {
    std::string text, comment;
    int line = 0;
    // ↓ BuildProgram 填
    std::string name;
    VarDecl decl{};
    std::vector<uint16_t> inits;
};

struct Program {
    std::vector<DataLine> data;
    std::vector<Block>    code;
    std::vector<std::string> labels;    // 標籤編號 → 名稱（BuildProgram 填）
    // 錯誤（BuildProgram / UploadProgram 失敗時）
    std::string error;
    int errorLine = 0;                  // 原始文字的行號
    int errorBlock = -1;                // 第幾塊積木（-1 = 不是積木）
};

bool LoadProgramText(const std::string& text, Program& out);
bool BuildProgram(Program& p);          // 失敗時 p.error 有英文訊息
int  UploadProgram(Program& p);         // 回傳 ASM_*；ASM_OK 以外 p.error 有訊息
std::string ProgramToText(const Program& p);
std::string DefaultProgramText();       // 新關卡的預設程式

// 由指令名稱（含別名，例如 jz、movsb）查 opcode；找不到回傳 -1
int  LookupMnemonic(const std::string& lowerName);
// 所有指令寫法（含別名 jz、jc…），照表的順序；Tab 補全用
std::vector<std::string> MnemonicNames();
// 由名稱查機器人內建程序（不分大小寫）；找不到回傳 -1
int  LookupBuiltin(const std::string& name);
