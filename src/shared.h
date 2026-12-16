// =============================================================================
//  shared.h — C++ 和組語核心之間的共用資料契約
//
//  !! 這個檔案和 asm/core.inc 是「同一份契約」的 C++ 版和組語版。       !!
//  !! 改了這裡的常數或 struct，就一定要同步改 core.inc，反之亦然。       !!
//  CheckCoreLayout() 會在啟動時比對兩邊的大小，不一致就拒絕執行。
//
//  兩邊只透過這些全域資料溝通：
//    C++ 填 g_level、g_code、g_vars、g_init → 呼叫 Core_Assemble、Core_Reset
//    C++ 每個時脈呼叫 Core_Step → 讀 g_state 畫畫面
// =============================================================================
#pragma once
#include <cstdint>
#include <cstddef>

// ---------------------------------------------------------------- 尺寸
constexpr int MAP_MAX_W = 32;                       // 地圖最大寬高；每關實際的大小在 g_level.mapW / mapH
constexpr int MAP_MAX_H = 20;
constexpr int MAP_STRIDE = MAP_MAX_W;               // 位址 = y * MAP_STRIDE + x
constexpr int MAP_CELLS = MAP_MAX_W * MAP_MAX_H;    // 實際大小以外的格子都是牆
constexpr int MEM_SIZE = 1024;
constexpr int STACK_RESERVE = 64;
constexpr int MAX_INSTR = 256;
constexpr int MAX_VARS = 32;
constexpr int MAX_INIT = 512;
constexpr int MAX_LABELS = 64;
constexpr int MAX_ENEMIES = 8;
constexpr int MAX_IO = 32;

// ---------------------------------------------------------------- 暫存器
enum : uint8_t {
    R_AX, R_CX, R_DX, R_BX, R_SP, R_BP, R_SI, R_DI,   // 0–7：16 位元
    R_AL, R_CL, R_DL, R_BL, R_AH, R_CH, R_DH, R_BH,   // 8–15：8 位元
    REG_NONE = 0xFF,
};
constexpr uint8_t SYM_NONE = 0xFF;

// ---------------------------------------------------------------- 旗標
constexpr uint16_t F_CF = 0x0001, F_PF = 0x0004, F_AF = 0x0010, F_ZF = 0x0040,
                   F_SF = 0x0080, F_DF = 0x0400, F_OF = 0x0800;

// ---------------------------------------------------------------- opcode
enum : uint8_t {
    OP_NOP, OP_LABEL, OP_PROC, OP_ENDP,                          // 0–3 假指令
    OP_MOV, OP_MOVZX, OP_MOVSX, OP_XCHG, OP_LEA,                 // 4–8
    OP_ADD, OP_SUB, OP_ADC, OP_SBB, OP_CMP,                      // 9–13
    OP_INC, OP_DEC, OP_NEG, OP_MUL, OP_IMUL,                     // 14–18
    OP_DIV, OP_IDIV, OP_CBW, OP_CWD,                             // 19–22
    OP_AND, OP_OR, OP_XOR, OP_NOT, OP_TEST,                      // 23–27
    OP_SHL, OP_SHR, OP_SAR, OP_ROL, OP_ROR, OP_RCL, OP_RCR,      // 28–34
    OP_JMP,                                                      // 35
    OP_JO, OP_JNO, OP_JB, OP_JAE, OP_JE, OP_JNE, OP_JBE, OP_JA,  // 36–43
    OP_JS, OP_JNS, OP_JP, OP_JNP, OP_JL, OP_JGE, OP_JLE, OP_JG,  // 44–51
    OP_LOOP, OP_LOOPE, OP_LOOPNE,                                // 52–54
    OP_PUSH, OP_POP, OP_PUSHA, OP_POPA, OP_PUSHF, OP_POPF,       // 55–60
    OP_CALL, OP_RET,                                             // 61–62
    OP_MOVS, OP_CMPS, OP_SCAS, OP_STOS, OP_LODS, OP_CLD, OP_STD, // 63–69
    OP_EXIT,                                                     // 70
    OP_IRET,                                                     // 71
    OP_COUNT,                                                    // 72
    OP_FIRST_REAL = OP_MOV,
};
static_assert(OP_COUNT == 72, "opcode list out of sync with core.inc");

constexpr uint8_t IF_REP = 1, IF_REPNE = 2;

// ---------------------------------------------------------------- 運算元
enum : uint8_t { OPK_NONE, OPK_REG, OPK_IMM, OPK_MEM, OPK_LABEL, OPK_BUILTIN };
enum : uint8_t { SYMA_OFFSET, SYMA_TYPE, SYMA_LENGTHOF, SYMA_SIZEOF };

// ---------------------------------------------------------------- 機器人內建程序
enum : uint8_t {
    BI_FORWARD, BI_TURNLEFT, BI_TURNRIGHT, BI_SCAN, BI_PICK, BI_DROP,
    BI_READINT, BI_WRITEINT, BI_READLOCK, BI_UNLOCK, BI_BATTERY, BI_COUNT
};

// ---------------------------------------------------------------- 狀態與錯誤
enum : uint8_t { ST_READY, ST_RUNNING, ST_WON, ST_FAULT };
enum : uint8_t {
    FAULT_NONE, FAULT_COLLISION, FAULT_VIRUS, FAULT_BATTERY_EMPTY, FAULT_ACCESS_DENIED,
    FAULT_WRONG_OUTPUT, FAULT_INVALID_ACTION, FAULT_DIVIDE_ERROR, FAULT_STACK,
    FAULT_INVALID_MEMORY, FAULT_TIMEOUT, FAULT_GOAL_NOT_MET, FAULT_NOT_IMPL, FAULT_BAD_INSTR,
    FAULT_NOT_READY,            // irq: 的關卡：在中斷處理程序外面 ReadInt（資料只在中斷時才到）
};
enum : uint8_t {
    ASM_OK, ASM_UNDEF_LABEL, ASM_DUP_LABEL, ASM_SIZE_MISMATCH, ASM_SIZE_UNKNOWN,
    ASM_BAD_OPERANDS, ASM_DATA_TOO_BIG, ASM_TOO_MANY, ASM_BAD_VAR, ASM_BAD_SYMBOL,
    ASM_IMM_RANGE, ASM_BAD_ADDRESSING,
};

// ---------------------------------------------------------------- 地圖
constexpr uint8_t TILE_TYPE_MASK = 0x0F;
enum : uint8_t {
    T_EMPTY, T_WALL, T_BIT, T_PACKET, T_SLOT, T_EXIT, T_DOOR, T_DOOR_OPEN,
    T_SWITCH, T_LOCK, T_ICE, T_PORTAL, T_BELT, T_INPUT, T_OUTPUT, T_VIRUS,
};
constexpr uint8_t SLOT_FILLED = 0x10;
enum : uint8_t { DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT };
enum : uint8_t { GOAL_AT_EXIT = 1, GOAL_ALL_BITS = 2, GOAL_ALL_PACKETS = 4, GOAL_ALL_OUTPUT = 8, GOAL_MEM = 16 };
// 記憶體映射 I/O：顏色 F（高 4 位元 = 0F0h）的門接在這個位址；這個 WORD 不是 0 就打開，是 0 就關上（機器人站在門上時不關）
constexpr uint16_t MMIO_DOOR = 0x0380;
constexpr uint8_t  MMIO_COLOR = 0xF0;
enum : uint8_t { LF_HIDDEN = 1, LF_BATTERY = 2, LF_SCAN_DX = 4 };   // LF_SCAN_DX：call Scan 也把格子參數放進 DX

// =============================================================================
//  struct（跟 core.inc 的 STRUCT 一個欄位一個欄位對應，1 byte 對齊）
// =============================================================================
#pragma pack(push, 1)

struct Operand {
    uint8_t  kind, reg, idx, sym, attr, psize;
    uint16_t val;
};

struct Insn {
    uint8_t op, osize, iflags, ipad;
    Operand dst, src;
};

struct VarDecl {
    uint8_t  vtype, vsize;
    uint16_t vcount, vinit, vninit, vaddr, vpad;
};

struct Enemy {
    uint8_t ex, ey, edir, ealive;
};

struct LevelDef {
    uint8_t  startX, startY, startDir, lflags, goal, nenemies, ninputs, noutputs;
    uint16_t lbattery, maxClocks, starBlocks, starClocks, lockValue, unlockKey;
    uint8_t  mapW, mapH;        // 這關地圖實際的寬高
    uint8_t  lmap[MAP_CELLS];
    Enemy    lenemies[MAX_ENEMIES];
    int16_t  inputs[MAX_IO];
    int16_t  outputs[MAX_IO];
    uint16_t memAddr;           // goal: mem：exit 時從這個位址開始的 nmem 個 WORD 要等於 memWant
    uint8_t  nmem, mempad;
    int16_t  memWant[MAX_IO];
    uint16_t irqEvery;          // irq: <n>：每 n 個時脈中斷一次（0 = 沒有中斷）
    uint16_t irqIP;             // 中斷處理程序（玩家的 Interrupt PROC）的積木位置；0FFFFh = 沒寫
};

struct GameState {
    uint16_t regs[8];           // AX CX DX BX SP BP SI DI
    uint16_t vip;
    uint16_t vflags;
    uint32_t clocks;
    uint8_t  status, fault;
    uint16_t curIP;
    uint16_t lastAddr;
    uint8_t  lastSize, stars;
    uint8_t  rx, ry, rdir, holding;
    uint16_t bitsGot, battery;
    uint16_t inPos, outPos, slotsLeft;
    uint8_t  prx, pry;
    uint8_t  map[MAP_CELLS];
    uint8_t  seen[MAP_CELLS];
    Enemy    enemies[MAX_ENEMIES];
    uint8_t  mem[MEM_SIZE];
    uint32_t irqNext;           // 下一次中斷的時脈
    uint8_t  inIrq, irqpad[3];  // 1 = 正在中斷處理程序裡（IRET 之前不會再中斷）
};

#pragma pack(pop)

static_assert(sizeof(Operand) == 8, "Operand");
static_assert(sizeof(Insn) == 20, "Insn");
static_assert(sizeof(VarDecl) == 12, "VarDecl");
static_assert(sizeof(LevelDef) == 894, "LevelDef");
static_assert(sizeof(GameState) == 2392, "GameState");
static_assert(offsetof(LevelDef, lmap) == 22 && offsetof(LevelDef, inputs) == 694, "LevelDef layout");
static_assert(offsetof(GameState, map) == 48 && offsetof(GameState, mem) == 1360, "GameState layout");

// =============================================================================
//  組語那邊的全域資料與程序（state.asm、cpu.asm …）
// =============================================================================
extern "C" {
    extern GameState g_state;
    extern LevelDef  g_level;
    extern Insn     g_code[MAX_INSTR];
    extern VarDecl   g_vars[MAX_VARS];
    extern uint16_t  g_init[MAX_INIT];
    extern uint16_t  g_labelIP[MAX_LABELS];
    extern uint16_t  g_ninstr, g_nvars, g_ninit, g_nlabels;
    extern uint8_t   g_asmError;
    extern uint16_t  g_asmErrIP;
    extern uint16_t  g_blockCount;
    extern uint16_t  g_dataEnd;
    extern uint32_t  g_layout[12];

    int  __stdcall Core_Assemble(void);   // 回傳 ASM_*
    void __stdcall Core_Reset(void);
    int  __stdcall Core_Step(void);       // 回傳 ST_*
    void __stdcall Core_DumpState(void);  // Irvine32 主控台輸出
}

// 啟動時呼叫：確認 shared.h 和 core.inc 一致。不一致時把說明寫進 msg。
bool CheckCoreLayout(char* msg, size_t msgSize);

// 顯示用的名稱
const char* FaultName(int fault);
const char* AsmErrorName(int err);
const char* BuiltinName(int id);
const char* TileName(int type);
