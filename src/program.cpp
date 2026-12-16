// =============================================================================
//  program.cpp — MASM 子集合的解析器（文字 → 積木 → Insn）
//  標籤換位址、.data 配置、運算元大小檢查都在組語的 Core_Assemble 做，這裡只負責
//  「把文字看懂」：認出指令、暫存器、數字、變數、標籤。
// =============================================================================
#include "program.h"
#include "util.h"
#include <map>
#include <cstring>

// ---------------------------------------------------------------- 指令表
struct Mnemonic { const char* name; uint8_t op; uint8_t size; };
static const Mnemonic kMnemonics[] = {
    {"mov",OP_MOV,0}, {"movzx",OP_MOVZX,0}, {"movsx",OP_MOVSX,0}, {"xchg",OP_XCHG,0}, {"lea",OP_LEA,0},
    {"add",OP_ADD,0}, {"sub",OP_SUB,0}, {"adc",OP_ADC,0}, {"sbb",OP_SBB,0}, {"cmp",OP_CMP,0},
    {"inc",OP_INC,0}, {"dec",OP_DEC,0}, {"neg",OP_NEG,0}, {"mul",OP_MUL,0}, {"imul",OP_IMUL,0},
    {"div",OP_DIV,0}, {"idiv",OP_IDIV,0}, {"cbw",OP_CBW,0}, {"cwd",OP_CWD,0},
    {"and",OP_AND,0}, {"or",OP_OR,0}, {"xor",OP_XOR,0}, {"not",OP_NOT,0}, {"test",OP_TEST,0},
    {"shl",OP_SHL,0}, {"sal",OP_SHL,0}, {"shr",OP_SHR,0}, {"sar",OP_SAR,0},
    {"rol",OP_ROL,0}, {"ror",OP_ROR,0}, {"rcl",OP_RCL,0}, {"rcr",OP_RCR,0},
    {"jmp",OP_JMP,0},
    {"jo",OP_JO,0}, {"jno",OP_JNO,0},
    {"jb",OP_JB,0}, {"jc",OP_JB,0}, {"jnae",OP_JB,0},
    {"jae",OP_JAE,0}, {"jnb",OP_JAE,0}, {"jnc",OP_JAE,0},
    {"je",OP_JE,0}, {"jz",OP_JE,0}, {"jne",OP_JNE,0}, {"jnz",OP_JNE,0},
    {"jbe",OP_JBE,0}, {"jna",OP_JBE,0}, {"ja",OP_JA,0}, {"jnbe",OP_JA,0},
    {"js",OP_JS,0}, {"jns",OP_JNS,0}, {"jp",OP_JP,0}, {"jpe",OP_JP,0}, {"jnp",OP_JNP,0}, {"jpo",OP_JNP,0},
    {"jl",OP_JL,0}, {"jnge",OP_JL,0}, {"jge",OP_JGE,0}, {"jnl",OP_JGE,0},
    {"jle",OP_JLE,0}, {"jng",OP_JLE,0}, {"jg",OP_JG,0}, {"jnle",OP_JG,0},
    {"loop",OP_LOOP,0}, {"loope",OP_LOOPE,0}, {"loopz",OP_LOOPE,0}, {"loopne",OP_LOOPNE,0}, {"loopnz",OP_LOOPNE,0},
    {"push",OP_PUSH,0}, {"pop",OP_POP,0}, {"pusha",OP_PUSHA,0}, {"popa",OP_POPA,0},
    {"pushf",OP_PUSHF,0}, {"popf",OP_POPF,0},
    {"call",OP_CALL,0}, {"ret",OP_RET,0},
    {"movsb",OP_MOVS,1}, {"movsw",OP_MOVS,2}, {"cmpsb",OP_CMPS,1}, {"cmpsw",OP_CMPS,2},
    {"scasb",OP_SCAS,1}, {"scasw",OP_SCAS,2}, {"stosb",OP_STOS,1}, {"stosw",OP_STOS,2},
    {"lodsb",OP_LODS,1}, {"lodsw",OP_LODS,2},
    {"cld",OP_CLD,0}, {"std",OP_STD,0}, {"exit",OP_EXIT,0}, {"iret",OP_IRET,0},
};

static const Mnemonic* FindMnemonic(const std::string& lowerName) {
    for (const auto& m : kMnemonics)
        if (lowerName == m.name) return &m;
    return nullptr;
}

int LookupMnemonic(const std::string& lowerName) {
    const Mnemonic* m = FindMnemonic(lowerName);
    return m ? m->op : -1;
}

std::vector<std::string> MnemonicNames() {
    std::vector<std::string> out;
    for (const auto& m : kMnemonics) out.push_back(m.name);
    return out;
}

int LookupBuiltin(const std::string& name) {
    std::string l = Lower(name);
    for (int i = 0; i < BI_COUNT; i++)
        if (l == Lower(BuiltinName(i))) return i;
    return -1;
}

static int LookupReg(const std::string& l) {
    static const char* names[16] = { "ax","cx","dx","bx","sp","bp","si","di",
                                     "al","cl","dl","bl","ah","ch","dh","bh" };
    for (int i = 0; i < 16; i++) if (l == names[i]) return i;
    return -1;
}

static Operand NoOperand() {
    Operand o{};
    o.kind = OPK_NONE; o.reg = REG_NONE; o.idx = REG_NONE; o.sym = SYM_NONE;
    return o;
}

// 去掉分號後面的註解（引號裡的分號不算）
static void SplitComment(const std::string& line, std::string& code, std::string& comment) {
    char quote = 0;
    for (size_t i = 0; i < line.size(); i++) {
        char c = line[i];
        if (quote) { if (c == quote) quote = 0; continue; }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == ';') { code = line.substr(0, i); comment = Trim(line.substr(i + 1)); return; }
    }
    code = line; comment.clear();
}

// 用逗號切運算元（括號和引號裡的逗號不算）
static std::vector<std::string> SplitOperands(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0; char quote = 0;
    for (char c : s) {
        if (quote) { cur += c; if (c == quote) quote = 0; continue; }
        if (c == '\'' || c == '"') { quote = c; cur += c; continue; }
        if (c == '[' || c == '(') depth++;
        if (c == ']' || c == ')') depth--;
        if (c == ',' && depth == 0) { out.push_back(Trim(cur)); cur.clear(); continue; }
        cur += c;
    }
    if (!Trim(cur).empty() || !out.empty()) out.push_back(Trim(cur));
    return out;
}

// =============================================================================
//  文字 → Program（只切行、分區，不解析指令）
// =============================================================================
bool LoadProgramText(const std::string& text, Program& out) {
    out = Program{};
    enum { SEC_NONE, SEC_DATA, SEC_CODE } sec = SEC_CODE;
    auto lines = SplitLines(text);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string code, comment;
        SplitComment(lines[i], code, comment);
        code = Trim(code);
        if (code.empty()) continue;
        std::string l = Lower(code);
        std::string first = SplitWords(l)[0];
        if (first == ".data") { sec = SEC_DATA; continue; }
        if (first == ".code") { sec = SEC_CODE; continue; }
        // 課本程式常見、但遊戲裡用不到的指示詞：直接略過
        if (first == "include" || first == "includelib" || first == "option" || first == "end" ||
            first == ".386" || first == ".486" || first == ".586" || first == ".686" ||
            first == ".model" || first == ".stack" || first == ".const")
            continue;

        int lineNo = (int)i + 1;
        if (sec == SEC_DATA) {
            DataLine d; d.text = code; d.comment = comment; d.line = lineNo;
            out.data.push_back(d);
            continue;
        }
        // "label:" 後面還有指令 → 拆成兩塊積木（next: mov al, arr[si] 也要拆）
        // 只有冒號在第一個 [ 前面才算標籤，冒號前面也必須是一個名字
        size_t colon = code.find(':');
        size_t bracket = code.find('[');
        if (colon != std::string::npos && (bracket == std::string::npos || colon < bracket) &&
            IsIdentifier(Trim(code.substr(0, colon)))) {
            Block lb; lb.text = Trim(code.substr(0, colon)) + ":"; lb.line = lineNo;
            std::string rest = Trim(code.substr(colon + 1));
            if (!rest.empty() && rest[0] == ':') rest = Trim(rest.substr(1));   // label::
            if (rest.empty()) lb.comment = comment;
            out.code.push_back(lb);
            if (!rest.empty()) {
                Block b; b.text = rest; b.comment = comment; b.line = lineNo;
                out.code.push_back(b);
            }
            continue;
        }
        Block b; b.text = code; b.comment = comment; b.line = lineNo;
        out.code.push_back(b);
    }
    return true;
}

std::string DefaultProgramText() {
    return "main PROC\n    \n    exit\nmain ENDP\n";
}

std::string ProgramToText(const Program& p) {
    std::string s;
    auto withComment = [](const std::string& t, const std::string& c) {
        if (c.empty()) return t;
        std::string padded = t;
        while (padded.size() < 28) padded += ' ';
        return padded + "; " + c;
    };
    if (!p.data.empty()) {
        s += ".data\n";
        for (const auto& d : p.data) s += withComment(d.text, d.comment) + "\n";
        s += "\n.code\n";
    }
    for (const auto& b : p.code) {
        std::string l = Lower(b.text);
        bool flush = (!b.text.empty() && b.text.back() == ':') ||
                     l.find(" proc") != std::string::npos || l.find(" endp") != std::string::npos;
        s += withComment((flush ? "" : "    ") + b.text, b.comment) + "\n";
    }
    return s;
}

// =============================================================================
//  BuildProgram：每一行解析成 Insn / VarDecl
// =============================================================================
struct Ctx {
    Program* p;
    std::map<std::string, int> vars;      // 小寫名稱 → 變數編號
    std::map<std::string, int> labels;    // 小寫名稱 → 標籤編號
    std::map<std::string, int> consts;    // NAME = 5 / NAME EQU 5
    std::map<std::string, int> labelIP;   // 小寫名稱 → 標籤所在的積木 IP（.data 的跳躍表用）
    bool inData = false;                  // 正在解析 .data：標籤名稱可以當值（= 積木 IP）
};

static bool Fail(Program& p, int line, int block, const std::string& msg) {
    p.error = msg; p.errorLine = line; p.errorBlock = block;
    return false;
}

// 數字或常數
static bool ParseValue(Ctx& ctx, const std::string& s, int& v) {
    if (ParseNumber(s, v)) return true;
    auto it = ctx.consts.find(Lower(Trim(s)));
    if (it != ctx.consts.end()) { v = it->second; return true; }
    if (ctx.inData) {                     // table WORD goNorth, goEast …：存標籤的積木 IP
        auto lb = ctx.labelIP.find(Lower(Trim(s)));
        if (lb != ctx.labelIP.end()) { v = lb->second; return true; }
    }
    return false;
}

// ---- 一行 .data：name TYPE 值, 值, n DUP(值) ----
static bool ParseDataLine(Ctx& ctx, DataLine& d, int index, std::string& err) {
    auto words = SplitWords(d.text);
    if (words.size() < 3) { err = "Expected: name TYPE value"; return false; }
    d.name = words[0];
    std::string type = Lower(words[1]);
    if (!IsIdentifier(d.name)) { err = "Bad variable name '" + d.name + "'"; return false; }
    if (type == "byte" || type == "db")       { d.decl.vtype = 1; d.decl.vsize = 1; }
    else if (type == "sbyte")                 { d.decl.vtype = 2; d.decl.vsize = 1; }
    else if (type == "word" || type == "dw")  { d.decl.vtype = 3; d.decl.vsize = 2; }
    else if (type == "sword")                 { d.decl.vtype = 4; d.decl.vsize = 2; }
    else { err = "Unknown type '" + words[1] + "' (use BYTE, SBYTE, WORD, SWORD)"; return false; }

    // 型別後面的全部文字
    size_t pos = d.text.find(words[1], d.text.find(words[0]) + words[0].size()) + words[1].size();
    std::string rest = Trim(d.text.substr(pos));
    std::vector<int> values;
    for (const std::string& item : SplitOperands(rest)) {
        std::string li = Lower(item);
        size_t dup = li.find("dup");
        if (dup != std::string::npos) {                       // n DUP(v)
            int n, v = 0;
            if (!ParseValue(ctx, item.substr(0, dup), n) || n <= 0) { err = "Bad DUP count"; return false; }
            size_t lp = item.find('('), rp = item.rfind(')');
            if (lp == std::string::npos || rp == std::string::npos || rp < lp) { err = "Expected DUP(value)"; return false; }
            std::string inner = Trim(item.substr(lp + 1, rp - lp - 1));
            if (inner != "?" && !ParseValue(ctx, inner, v)) { err = "Bad DUP value"; return false; }
            for (int k = 0; k < n && values.size() <= (size_t)MEM_SIZE; k++) values.push_back(v);
        } else if (item.size() >= 2 && (item[0] == '"' || (item[0] == '\'' && item.size() > 3)) && item.back() == item[0]) {
            for (size_t k = 1; k + 1 < item.size(); k++) values.push_back((unsigned char)item[k]);   // 字串
        } else if (item == "?") {
            values.push_back(0);
        } else {
            int v;
            if (!ParseValue(ctx, item, v)) { err = "Bad value '" + item + "'"; return false; }
            values.push_back(v);
        }
    }
    if (values.empty()) { err = "Missing initial value"; return false; }
    if (values.size() > (size_t)MEM_SIZE) { err = "Array too big"; return false; }
    // 跟 MASM 一樣：放不進去的初始值直接報錯（b BYTE 300 不能偷偷變成 44）
    // 有號、無號的寫法都接受：BYTE / SBYTE 是 -128..255，WORD / SWORD 是 -32768..65535
    int lo = d.decl.vsize == 1 ? -128 : -32768;
    int hi = d.decl.vsize == 1 ? 255 : 65535;
    for (int v : values)
        if (v < lo || v > hi) {
            err = "Value " + std::to_string(v) + " does not fit in " + Upper(words[1]) +
                  " (" + std::to_string(lo) + ".." + std::to_string(hi) + ")";
            return false;
        }
    d.decl.vcount = (uint16_t)values.size();
    bool allSame = true;
    for (int v : values) if (v != values[0]) allSame = false;
    d.inits.clear();
    if (allSame) d.inits.push_back((uint16_t)values[0]);
    else for (int v : values) d.inits.push_back((uint16_t)v);
    d.decl.vninit = (uint16_t)d.inits.size();
    (void)index;
    return true;
}

// ---- 記憶體運算元：[bx]、[si+2]、arr[si]、arr+4、[bx+si] ----
static bool ParseMemory(Ctx& ctx, const std::string& s, Operand& op, std::string& err) {
    op.kind = OPK_MEM;
    std::string t;
    for (char c : s) t += (c == '[' || c == ']') ? '+' : c;
    int sign = +1, disp = 0;
    std::string term;
    auto flushTerm = [&]() -> bool {
        std::string w = Trim(term); term.clear();
        if (w.empty()) return true;
        std::string lw = Lower(w);
        int r = LookupReg(lw);
        if (r >= 0) {
            if (sign < 0) { err = "Registers cannot be subtracted"; return false; }
            if (r != R_BX && r != R_BP && r != R_SI && r != R_DI) {
                err = "Only BX, BP, SI, DI can be used inside [ ]"; return false;
            }
            if (op.reg == REG_NONE) op.reg = (uint8_t)r;
            else if (op.idx == REG_NONE) op.idx = (uint8_t)r;
            else { err = "Too many registers in address"; return false; }
            return true;
        }
        auto v = ctx.vars.find(lw);
        if (v != ctx.vars.end()) {
            if (op.sym != SYM_NONE || sign < 0) { err = "Bad address expression"; return false; }
            op.sym = (uint8_t)v->second;
            return true;
        }
        int n;
        if (ParseValue(ctx, w, n)) { disp += sign * n; return true; }
        err = "Unknown name '" + w + "' in address";
        return false;
    };
    for (char c : t) {
        if (c == '+' || c == '-') {
            if (!flushTerm()) return false;
            sign = (c == '-') ? -1 : +1;
        } else term += c;
    }
    if (!flushTerm()) return false;
    // 真的 x86：基底 BX/BP 在前、索引 SI/DI 在後
    if ((op.reg == R_SI || op.reg == R_DI) && (op.idx == R_BX || op.idx == R_BP)) std::swap(op.reg, op.idx);
    op.val = (uint16_t)disp;
    return true;
}

static bool ParseOperand(Ctx& ctx, const std::string& raw, Operand& op, std::string& err) {
    op = NoOperand();
    std::string s = Trim(raw);
    std::string l = Lower(s);
    std::string rest;

    // BYTE PTR / WORD PTR
    struct { const char* w; uint8_t size; } ptrs[] = { {"byte ptr",1}, {"sbyte ptr",1}, {"word ptr",2}, {"sword ptr",2} };
    for (auto& p : ptrs) {
        size_t n = std::strlen(p.w);
        if (l.compare(0, n, p.w) == 0) {
            op.psize = p.size;
            s = Trim(s.substr(n)); l = Lower(s);
            Operand mem = NoOperand();
            if (!ParseMemory(ctx, s, mem, err)) return false;
            mem.psize = p.size;
            op = mem;
            return true;
        }
    }

    // OFFSET / TYPE / LENGTHOF / SIZEOF 變數
    struct { const char* w; uint8_t attr; } ops[] = { {"offset",SYMA_OFFSET}, {"type",SYMA_TYPE},
                                                     {"lengthof",SYMA_LENGTHOF}, {"sizeof",SYMA_SIZEOF} };
    for (auto& o : ops) {
        if (StartsWithWord(l, o.w, &rest)) {
            std::string name = Trim(rest), extra;
            size_t plus = name.find_first_of("+-");
            if (plus != std::string::npos) { extra = name.substr(plus); name = Trim(name.substr(0, plus)); }
            auto v = ctx.vars.find(name);
            if (v == ctx.vars.end()) { err = "Unknown variable '" + name + "'"; return false; }
            op.kind = OPK_IMM; op.sym = (uint8_t)v->second; op.attr = o.attr;
            int n = 0;
            if (!extra.empty()) {
                if (!ParseValue(ctx, extra.substr(1), n)) { err = "Bad offset '" + extra + "'"; return false; }
                if (extra[0] == '-') n = -n;
            }
            op.val = (uint16_t)n;
            return true;
        }
    }

    int r = LookupReg(l);
    if (r >= 0) { op.kind = OPK_REG; op.reg = (uint8_t)r; return true; }

    int n;
    if (ParseValue(ctx, s, n)) {
        if (n < -32768 || n > 65535) { err = "Constant too big for 16 bits"; return false; }
        op.kind = OPK_IMM; op.val = (uint16_t)n; return true;
    }

    if (IsIdentifier(s)) {
        auto v = ctx.vars.find(l);
        if (v != ctx.vars.end()) { op.kind = OPK_MEM; op.sym = (uint8_t)v->second; op.val = 0; return true; }
        auto lb = ctx.labels.find(l);
        if (lb != ctx.labels.end()) { op.kind = OPK_LABEL; op.val = (uint16_t)lb->second; return true; }
        int bi = LookupBuiltin(s);
        if (bi >= 0) { op.kind = OPK_BUILTIN; op.val = (uint16_t)bi; return true; }
        err = "Unknown name '" + s + "'";
        return false;
    }

    return ParseMemory(ctx, s, op, err);
}

static bool ParseCodeBlock(Ctx& ctx, Block& b, std::string& err) {
    Insn& in = b.insn;
    in = Insn{};
    in.dst = NoOperand();
    in.src = NoOperand();
    b.mnemonic.clear();
    std::string text = Trim(b.text);
    auto words = SplitWords(text);
    if (words.empty()) { in.op = OP_NOP; return true; }

    // 標籤
    if (text.back() == ':') {
        std::string name = Lower(Trim(text.substr(0, text.size() - 1)));
        while (!name.empty() && name.back() == ':') name.pop_back();
        in.op = OP_LABEL; in.dst.kind = OPK_LABEL; in.dst.val = (uint16_t)ctx.labels[name];
        return true;
    }
    // name PROC / name ENDP
    if (words.size() == 2 && Lower(words[1]) == "proc") {
        in.op = OP_PROC; in.dst.kind = OPK_LABEL; in.dst.val = (uint16_t)ctx.labels[Lower(words[0])];
        return true;
    }
    if (words.size() == 2 && Lower(words[1]) == "endp") { in.op = OP_ENDP; return true; }

    // 前綴
    size_t start = 0;
    std::string w0 = Lower(words[0]);
    if (w0 == "rep" || w0 == "repe" || w0 == "repz")   { in.iflags |= IF_REP;   start = 1; }
    if (w0 == "repne" || w0 == "repnz")                { in.iflags |= IF_REPNE; start = 1; }
    if (start >= words.size()) { err = "Missing instruction after " + words[0]; return false; }

    std::string mn = Lower(words[start]);
    const Mnemonic* m = FindMnemonic(mn);
    if (!m) { err = "Unknown instruction '" + words[start] + "'"; return false; }
    in.op = m->op;
    b.mnemonic = mn;
    if (start && (in.op < OP_MOVS || in.op > OP_LODS)) {
        err = words[0] + " only works in front of a string instruction (movsb, stosw, scasw ...)";
        return false;
    }
    if (m->size) in.dst.psize = m->size;       // MOVSB / MOVSW

    // 指令名稱後面的文字 = 運算元
    std::string lt = Lower(text);
    size_t pos = 0;
    for (size_t k = 0; k <= start; k++) {
        std::string wk = Lower(words[k]);
        pos = lt.find(wk, pos) + wk.size();
    }
    std::string operands = Trim(text.substr(pos));
    if (operands.empty()) return true;
    auto parts = SplitOperands(operands);
    if (parts.size() > 2) { err = "Too many operands"; return false; }
    if (!ParseOperand(ctx, parts[0], in.dst, err)) return false;
    if (parts.size() == 2 && !ParseOperand(ctx, parts[1], in.src, err)) return false;
    return true;
}

bool BuildProgram(Program& p) {
    p.error.clear(); p.errorLine = 0; p.errorBlock = -1;
    p.labels.clear();
    Ctx ctx; ctx.p = &p;

    // ---- 第一輪：常數、變數名稱、標籤名稱 ----
    auto addConst = [&](const std::string& text, int line, int block) -> int {
        auto w = SplitWords(text);
        if (w.size() == 3 && (w[1] == "=" || Lower(w[1]) == "equ")) {
            int v;
            if (!ParseValue(ctx, w[2], v)) return Fail(p, line, block, "Bad constant value"), -1;
            ctx.consts[Lower(w[0])] = v;
            return 1;
        }
        return 0;
    };
    std::vector<DataLine> realData;
    for (auto& d : p.data) {
        int c = addConst(d.text, d.line, -1);
        if (c < 0) return false;
        if (c == 0) realData.push_back(d);
    }
    p.data = realData;
    for (size_t i = 0; i < p.data.size(); i++) {
        std::string name = Lower(SplitWords(p.data[i].text)[0]);
        if (ctx.vars.count(name)) return Fail(p, p.data[i].line, -1, "Variable '" + name + "' defined twice");
        ctx.vars[name] = (int)i;
    }
    std::vector<Block> realCode;
    for (auto& b : p.code) {
        int c = addConst(b.text, b.line, -1);
        if (c < 0) return false;
        if (c == 0) realCode.push_back(b);
    }
    p.code = realCode;
    for (size_t i = 0; i < p.code.size(); i++) {
        std::string t = Trim(p.code[i].text);
        auto w = SplitWords(t);
        std::string name;
        if (!t.empty() && t.back() == ':') name = Lower(Trim(t.substr(0, t.find(':'))));
        else if (w.size() == 2 && Lower(w[1]) == "proc") name = Lower(w[0]);
        if (name.empty()) continue;
        if (!IsIdentifier(name)) return Fail(p, p.code[i].line, (int)i, "Bad label name '" + name + "'");
        if (LookupReg(name) >= 0 || LookupMnemonic(name) >= 0 || LookupBuiltin(name) >= 0)
            return Fail(p, p.code[i].line, (int)i, "'" + name + "' is a reserved word");
        if (ctx.vars.count(name)) return Fail(p, p.code[i].line, (int)i, "'" + name + "' is already a variable");
        if (!ctx.labels.count(name)) {          // 重複定義留給 Core_Assemble 抓（ASM_DUP_LABEL）
            ctx.labels[name] = (int)p.labels.size();
            ctx.labelIP[name] = (int)i;
            p.labels.push_back(name);
        }
    }
    if (p.data.size() > (size_t)MAX_VARS) return Fail(p, 0, -1, "Too many variables");
    if (p.code.size() > (size_t)MAX_INSTR) return Fail(p, 0, -1, "Program is too long");
    if (p.labels.size() > (size_t)MAX_LABELS) return Fail(p, 0, -1, "Too many labels");

    // ---- 第二輪：真正解析 ----
    ctx.inData = true;
    for (size_t i = 0; i < p.data.size(); i++) {
        std::string err;
        if (!ParseDataLine(ctx, p.data[i], (int)i, err)) return Fail(p, p.data[i].line, -1, err);
    }
    ctx.inData = false;
    for (size_t i = 0; i < p.code.size(); i++) {
        std::string err;
        if (!ParseCodeBlock(ctx, p.code[i], err)) return Fail(p, p.code[i].line, (int)i, err);
    }
    return true;
}

// =============================================================================
//  UploadProgram：填進組語的全域資料，呼叫 Core_Assemble
// =============================================================================
int UploadProgram(Program& p) {
    std::memset(g_code, 0, sizeof(Insn) * MAX_INSTR);
    std::memset(g_vars, 0, sizeof(VarDecl) * MAX_VARS);
    size_t pool = 0;
    for (const auto& d : p.data) pool += d.inits.size();
    if (p.code.size() > (size_t)MAX_INSTR || p.data.size() > (size_t)MAX_VARS || pool > (size_t)MAX_INIT) {
        Fail(p, 0, -1, AsmErrorName(ASM_TOO_MANY));
        return ASM_TOO_MANY;
    }
    for (size_t i = 0; i < p.code.size(); i++) g_code[i] = p.code[i].insn;
    g_ninstr = (uint16_t)p.code.size();

    uint16_t n = 0;
    for (size_t i = 0; i < p.data.size(); i++) {
        VarDecl v = p.data[i].decl;
        v.vinit = n;
        v.vninit = (uint16_t)p.data[i].inits.size();
        for (uint16_t x : p.data[i].inits) g_init[n++] = x;
        g_vars[i] = v;
    }
    g_nvars = (uint16_t)p.data.size();
    g_ninit = n;
    g_nlabels = (uint16_t)p.labels.size();

    int r = Core_Assemble();
    if (r != ASM_OK) {
        int ip = g_asmErrIP;
        if (ip != 0xFFFF && ip < (int)p.code.size())
            Fail(p, p.code[ip].line, ip, AsmErrorName(r));
        else
            Fail(p, p.data.empty() ? 0 : p.data[0].line, -1, std::string(AsmErrorName(r)) + " (in .data)");
    } else {
        // 讓 C++ 端也知道變數位址（記憶體視窗要用）
        for (size_t i = 0; i < p.data.size(); i++) p.data[i].decl.vaddr = g_vars[i].vaddr;
        // irq: 的關卡：計時中斷跳到叫 Interrupt 的 PROC（或標籤）；沒寫就不中斷
        g_level.irqIP = 0xFFFF;
        for (size_t i = 0; i < p.labels.size(); i++)
            if (Lower(p.labels[i]) == "interrupt") g_level.irqIP = g_labelIP[i];
    }
    return r;
}
