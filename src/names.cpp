// names.cpp — 契約檢查與顯示用的名稱
#include "shared.h"
#include <cstdio>

bool CheckCoreLayout(char* msg, size_t msgSize) {
    struct Item { const char* name; uint32_t cpp; };
    const Item expect[] = {
        { "SIZEOF GameState",    (uint32_t)sizeof(GameState) },
        { "SIZEOF LevelDef",     (uint32_t)sizeof(LevelDef) },
        { "SIZEOF Insn",         (uint32_t)sizeof(Insn) },
        { "SIZEOF VarDecl",      (uint32_t)sizeof(VarDecl) },
        { "OP_COUNT",            (uint32_t)OP_COUNT },
        { "MAP_CELLS",           (uint32_t)MAP_CELLS },
        { "MEM_SIZE",            (uint32_t)MEM_SIZE },
        { "BI_COUNT",            (uint32_t)BI_COUNT },
        { "GameState.mem",       (uint32_t)offsetof(GameState, mem) },
        { "LevelDef.inputs",     (uint32_t)offsetof(LevelDef, inputs) },
        { "MAP_STRIDE",          (uint32_t)MAP_STRIDE },
        { "LevelDef.lmap",       (uint32_t)offsetof(LevelDef, lmap) },
    };
    for (int i = 0; i < (int)(sizeof(expect) / sizeof(expect[0])); i++) {
        if (g_layout[i] != expect[i].cpp) {
            std::snprintf(msg, msgSize,
                "core.inc and shared.h are out of sync: %s is %u in asm but %u in C++",
                expect[i].name, g_layout[i], expect[i].cpp);
            return false;
        }
    }
    if (msgSize) msg[0] = 0;
    return true;
}

const char* FaultName(int f) {
    switch (f) {
    case FAULT_NONE:           return "OK";
    case FAULT_COLLISION:      return "Collision";
    case FAULT_VIRUS:          return "Virus Detected";
    case FAULT_BATTERY_EMPTY:  return "Battery Empty";
    case FAULT_ACCESS_DENIED:  return "Access Denied";
    case FAULT_WRONG_OUTPUT:   return "Wrong Output";
    case FAULT_INVALID_ACTION: return "Invalid Action";
    case FAULT_DIVIDE_ERROR:   return "Divide Error";
    case FAULT_STACK:          return "Stack Fault";
    case FAULT_INVALID_MEMORY: return "Invalid Memory";
    case FAULT_TIMEOUT:        return "Timeout (infinite loop or forgot CX before LOOP?)";
    case FAULT_GOAL_NOT_MET:   return "Goal Not Met";
    case FAULT_NOT_IMPL:       return "Not Implemented Yet";
    case FAULT_BAD_INSTR:      return "Bad Instruction";
    case FAULT_NOT_READY:      return "Input Not Ready (read it in the Interrupt PROC)";
    }
    return "Unknown Fault";
}

const char* AsmErrorName(int e) {
    switch (e) {
    case ASM_OK:             return "OK";
    case ASM_UNDEF_LABEL:    return "Undefined label (check spelling or missing ':')";
    case ASM_DUP_LABEL:      return "Label defined twice";
    case ASM_SIZE_MISMATCH:  return "Operand sizes do not match (e.g. mov ax, bl)";
    case ASM_SIZE_UNKNOWN:   return "Operand size unknown (add BYTE PTR / WORD PTR, e.g. mov word ptr [bx], 5)";
    case ASM_BAD_OPERANDS:   return "Invalid operands (cannot use two memory operands, or wrong type)";
    case ASM_DATA_TOO_BIG:   return ".data is too big";
    case ASM_TOO_MANY:       return "Program is too long";
    case ASM_BAD_VAR:        return "Bad variable declaration";
    case ASM_BAD_SYMBOL:     return "Bad symbol";
    case ASM_IMM_RANGE:      return "Constant does not fit in a byte";
    case ASM_BAD_ADDRESSING: return "Invalid addressing mode (use [bx/bp + si/di])";
    }
    return "Unknown assembler error";
}

const char* BuiltinName(int id) {
    static const char* names[BI_COUNT] = {
        "Forward", "TurnLeft", "TurnRight", "Scan", "Pick", "Drop",
        "ReadInt", "WriteInt", "ReadLock", "Unlock", "Battery",
    };
    return (id >= 0 && id < BI_COUNT) ? names[id] : "?";
}

const char* TileName(int t) {
    static const char* names[16] = {
        "Empty", "Wall", "Data Bit", "Packet", "Slot", "CPU Socket", "Gate (closed)", "Gate (open)",
        "Jumper Switch", "Encrypted Gate", "Frictionless Bus", "Jump Pointer", "Data Pipeline",
        "Input Port", "Output Port", "Virus",
    };
    return names[t & 15];
}
