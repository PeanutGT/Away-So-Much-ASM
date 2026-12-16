; =============================================================================
;  assemble.asm — Core_Assemble：把積木清單變成可以執行的程式
;
;  C++ 把每塊積木解析成 Instr（標籤、變數用編號表示）放進 g_code，
;  .data 宣告放進 g_vars / g_init。這裡負責「組譯器」的工作：
;    1. 配置 .data：決定每個變數在虛擬記憶體的位址
;    2. 建標籤表：標籤編號 → 積木 IP（重複定義就報錯）
;    3. 解析運算元：標籤換成 IP、變數換成位址、OFFSET/TYPE/LENGTHOF/SIZEOF 換成常數
;    4. 檢查運算元格式和大小（mov [bx], 5 沒寫 PTR、mov al, bx 大小不合…）
;    5. 數指令積木數（評分用）
;
;  注意：會直接改寫 g_code 裡的運算元，所以每次組譯前 C++ 都要重新填 g_code。
;  出錯時 g_asmError = ASM_*、g_asmErrIP = 出錯的積木（0FFFFh = .data）。
; =============================================================================
INCLUDE core.inc

; 運算元格式
FORM_NONE   EQU 0       ; 沒有運算元（字串指令的大小放在 dst.psize）
FORM_BIN    EQU 1       ; r/m, r/m/imm，兩邊大小一樣、不能兩個都是記憶體
FORM_UN     EQU 2       ; r/m
FORM_SHIFT  EQU 3       ; r/m, imm 或 CL
FORM_MOVX   EQU 4       ; r16, r/m8
FORM_LEA    EQU 5       ; r16, mem
FORM_JUMP   EQU 6       ; 標籤
FORM_CALL   EQU 7       ; 標籤或內建程序
FORM_PUSH   EQU 8       ; r/m16 或 imm
FORM_POP    EQU 9       ; r/m16
FORM_XCHG   EQU 10      ; r/m, r/m
FORM_PSEUDO EQU 11
FORM_RET    EQU 12      ; 沒有運算元，或立即值（RET n）

ASM_FAIL MACRO code:REQ
    mov   al, code
    call  Asm_Raise
ENDM

.data
asmEsp  DWORD 0
asmCur  DWORD 0FFFFh                ; 目前在檢查哪一塊（0FFFFh = .data）

; 每個 opcode 的運算元格式（順序必須跟 OP_* 編號一樣）
opForm  BYTE FORM_PSEUDO, FORM_PSEUDO, FORM_PSEUDO, FORM_PSEUDO     ; NOP LABEL PROC ENDP
        BYTE FORM_BIN, FORM_MOVX, FORM_MOVX, FORM_XCHG, FORM_LEA     ; MOV MOVZX MOVSX XCHG LEA
        BYTE FORM_BIN, FORM_BIN, FORM_BIN, FORM_BIN, FORM_BIN        ; ADD SUB ADC SBB CMP
        BYTE FORM_UN, FORM_UN, FORM_UN, FORM_UN, FORM_UN             ; INC DEC NEG MUL IMUL
        BYTE FORM_UN, FORM_UN, FORM_NONE, FORM_NONE                  ; DIV IDIV CBW CWD
        BYTE FORM_BIN, FORM_BIN, FORM_BIN, FORM_UN, FORM_BIN         ; AND OR XOR NOT TEST
        BYTE 7 DUP(FORM_SHIFT)                                       ; SHL SHR SAR ROL ROR RCL RCR
        BYTE FORM_JUMP                                               ; JMP
        BYTE 16 DUP(FORM_JUMP)                                       ; Jcc
        BYTE FORM_JUMP, FORM_JUMP, FORM_JUMP                         ; LOOP LOOPE LOOPNE
        BYTE FORM_PUSH, FORM_POP, FORM_NONE, FORM_NONE, FORM_NONE, FORM_NONE ; PUSH POP PUSHA POPA PUSHF POPF
        BYTE FORM_CALL, FORM_RET                                     ; CALL RET
        BYTE 7 DUP(FORM_NONE)                                        ; MOVS CMPS SCAS STOS LODS CLD STD
        BYTE FORM_NONE, FORM_NONE                                    ; EXIT IRET
opFormEnd LABEL BYTE
.ERRNZ (opFormEnd - opForm) - OP_COUNT, <opForm must have OP_COUNT entries>

.code
;-----------------------------------------------------------------------------
; Core_Assemble：回傳 EAX = ASM_*
;-----------------------------------------------------------------------------
Core_Assemble PROC
    push  ebx
    push  esi
    push  edi
    mov   asmEsp, esp
    mov   g_asmError, ASM_OK
    mov   g_asmErrIP, 0FFFFh
    mov   g_blockCount, 0
    mov   asmCur, 0FFFFh

    ; ---- 0. 數量上限 ----
    cmp   g_ninstr, MAX_INSTR
    ja    tooMany
    cmp   g_nvars, MAX_VARS
    ja    tooMany
    cmp   g_ninit, MAX_INIT
    ja    tooMany
    cmp   g_nlabels, MAX_LABELS
    ja    tooMany

    call  Asm_LayoutData            ; 1
    call  Asm_CollectLabels         ; 2

    ; ---- 3、4、5：逐塊處理 ----
    xor   edi, edi
nextInstr:
    cmp   di, g_ninstr
    jae   Asm_Abort
    mov   asmCur, edi
    imul  ebx, edi, SIZEOF Insn
    add   ebx, OFFSET g_code
    movzx eax, [ebx].Insn.op
    cmp   eax, OP_COUNT
    jb    @F
    ASM_FAIL ASM_BAD_OPERANDS
@@: cmp   eax, OP_FIRST_REAL
    jb    skip                      ; 標籤、PROC、ENDP
    inc   g_blockCount
    lea   esi, [ebx].Insn.dst
    call  Asm_Resolve
    lea   esi, [ebx].Insn.src
    call  Asm_Resolve
    call  Asm_CheckForm
skip:
    inc   edi
    jmp   nextInstr

tooMany:
    ASM_FAIL ASM_TOO_MANY

Asm_Abort::                         ; 正常結束和 Asm_Raise 都從這裡離開
    mov   esp, asmEsp
    movzx eax, g_asmError
    pop   edi
    pop   esi
    pop   ebx
    ret
Core_Assemble ENDP

;-----------------------------------------------------------------------------
; Asm_Raise：AL = ASM_*；記錄錯誤後直接結束 Core_Assemble
;-----------------------------------------------------------------------------
Asm_Raise PROC
    mov   g_asmError, al
    mov   eax, asmCur
    mov   g_asmErrIP, ax
    mov   esp, asmEsp
    jmp   Asm_Abort
Asm_Raise ENDP

;-----------------------------------------------------------------------------
; Asm_LayoutData：變數從位址 0 開始依序排，算出 g_dataEnd
;-----------------------------------------------------------------------------
Asm_LayoutData PROC
    xor   edx, edx                  ; 下一個可用位址
    xor   ecx, ecx                  ; 變數編號
    mov   esi, OFFSET g_vars
nextVar:
    cmp   cx, g_nvars
    jae   done
    mov   [esi].VarDecl.vaddr, dx
    movzx eax, [esi].VarDecl.vsize
    cmp   eax, 1
    je    @F
    cmp   eax, 2
    je    @F
    ASM_FAIL ASM_BAD_VAR
@@: movzx edi, [esi].VarDecl.vcount
    test  edi, edi
    jnz   @F
    ASM_FAIL ASM_BAD_VAR
@@: imul  eax, edi                  ; 變數大小 = 元素大小 × 個數
    add   edx, eax
    cmp   edx, MEM_SIZE - STACK_RESERVE
    jbe   @F
    ASM_FAIL ASM_DATA_TOO_BIG
@@: ; 初始值範圍：vninit ≥ 1、vinit + vninit ≤ g_ninit
    movzx eax, [esi].VarDecl.vninit
    test  eax, eax
    jnz   @F
    ASM_FAIL ASM_BAD_VAR
@@: movzx edi, [esi].VarDecl.vinit
    add   eax, edi
    movzx edi, g_ninit
    cmp   eax, edi
    jbe   @F
    ASM_FAIL ASM_BAD_VAR
@@: add   esi, SIZEOF VarDecl
    inc   ecx
    jmp   nextVar
done:
    mov   g_dataEnd, dx
    ret
Asm_LayoutData ENDP

;-----------------------------------------------------------------------------
; Asm_CollectLabels：g_labelIP[標籤編號] = 標籤（或 PROC）所在的積木 IP
;-----------------------------------------------------------------------------
Asm_CollectLabels PROC
    cld
    mov   edi, OFFSET g_labelIP
    mov   ecx, MAX_LABELS
    mov   ax, 0FFFFh
    rep   stosw

    xor   ecx, ecx
nextBlock:
    cmp   cx, g_ninstr
    jae   done
    mov   asmCur, ecx
    imul  ebx, ecx, SIZEOF Insn
    add   ebx, OFFSET g_code
    mov   al, [ebx].Insn.op
    cmp   al, OP_LABEL
    je    isLabel
    cmp   al, OP_PROC
    jne   next
isLabel:
    movzx eax, [ebx].Insn.dst.val
    cmp   ax, g_nlabels
    jb    @F
    ASM_FAIL ASM_BAD_SYMBOL
@@: cmp   g_labelIP[eax*2], 0FFFFh
    je    @F
    ASM_FAIL ASM_DUP_LABEL
@@: mov   g_labelIP[eax*2], cx
next:
    inc   ecx
    jmp   nextBlock
done:
    ret
Asm_CollectLabels ENDP

;-----------------------------------------------------------------------------
; Asm_Resolve：ESI = Operand*。把標籤、變數換成真正的數字，並檢查暫存器編號。
;-----------------------------------------------------------------------------
Asm_Resolve PROC USES ebx
    movzx eax, [esi].Operand.kind
    cmp   eax, OPK_LABEL
    jne   notLabel
    ; ---- 標籤 → 積木 IP ----
    movzx eax, [esi].Operand.val
    cmp   ax, g_nlabels
    jae   undef
    mov   ax, g_labelIP[eax*2]
    cmp   ax, 0FFFFh
    je    undef
    mov   [esi].Operand.val, ax
    ret
undef:
    ASM_FAIL ASM_UNDEF_LABEL

notLabel:
    cmp   eax, OPK_BUILTIN
    jne   @F
    cmp   [esi].Operand.val, BI_COUNT
    jb    ok
    ASM_FAIL ASM_BAD_SYMBOL
@@:
    movzx edx, [esi].Operand.sym
    cmp   edx, SYM_NONE
    je    checkRegs
    cmp   dx, g_nvars
    jb    @F
    ASM_FAIL ASM_BAD_SYMBOL
@@: imul  ebx, edx, SIZEOF VarDecl
    add   ebx, OFFSET g_vars                ; EBX → VarDecl
    cmp   eax, OPK_MEM
    je    symMem
    cmp   eax, OPK_IMM
    je    symImm
    ASM_FAIL ASM_BAD_OPERANDS

symMem:     ; arr、arr[si]、arr+2 → 位移加上變數位址；沒寫 PTR 就用變數的型別
    mov   ax, [ebx].VarDecl.vaddr
    add   [esi].Operand.val, ax
    cmp   [esi].Operand.psize, 0
    jne   checkRegs
    mov   al, [ebx].VarDecl.vsize
    mov   [esi].Operand.psize, al
    jmp   checkRegs

symImm:     ; OFFSET / TYPE / LENGTHOF / SIZEOF
    movzx ecx, [esi].Operand.attr
    cmp   ecx, SYMA_OFFSET
    jne   @F
    mov   ax, [ebx].VarDecl.vaddr
    add   [esi].Operand.val, ax
    jmp   ok
@@: cmp   ecx, SYMA_TYPE
    jne   @F
    movzx ax, [ebx].VarDecl.vsize
    mov   [esi].Operand.val, ax
    jmp   ok
@@: cmp   ecx, SYMA_LENGTHOF
    jne   @F
    mov   ax, [ebx].VarDecl.vcount
    mov   [esi].Operand.val, ax
    jmp   ok
@@: cmp   ecx, SYMA_SIZEOF
    jne   badSym
    movzx eax, [ebx].VarDecl.vsize
    movzx ecx, [ebx].VarDecl.vcount
    imul  eax, ecx
    mov   [esi].Operand.val, ax
    jmp   ok
badSym:
    ASM_FAIL ASM_BAD_SYMBOL

checkRegs:
    movzx eax, [esi].Operand.kind
    cmp   eax, OPK_REG
    jne   @F
    cmp   [esi].Operand.reg, 16
    jb    ok
    ASM_FAIL ASM_BAD_OPERANDS
@@: cmp   eax, OPK_MEM
    jne   ok
    ; 定址模式：基底只能是 BX/BP、索引只能是 SI/DI（跟真的 16 位元 x86 一樣）
    ; 只有一個暫存器時 BX、BP、SI、DI 都可以
    movzx eax, [esi].Operand.reg
    movzx edx, [esi].Operand.idx
    cmp   eax, REG_NONE
    je    oneReg
    cmp   edx, REG_NONE
    je    oneRegA
    ; 兩個暫存器：一個要是 BX/BP，另一個要是 SI/DI
    cmp   eax, R_BX
    je    @F
    cmp   eax, R_BP
    jne   badAddr
@@: cmp   edx, R_SI
    je    ok
    cmp   edx, R_DI
    je    ok
    jmp   badAddr
oneRegA:
    mov   edx, eax
oneReg:
    cmp   edx, REG_NONE
    je    ok
    cmp   edx, R_BX
    je    ok
    cmp   edx, R_BP
    je    ok
    cmp   edx, R_SI
    je    ok
    cmp   edx, R_DI
    je    ok
badAddr:
    ASM_FAIL ASM_BAD_ADDRESSING
ok:
    ret
Asm_Resolve ENDP

;-----------------------------------------------------------------------------
; Asm_OpSize：ESI = Operand* → EAX = 大小（1、2；0 = 不知道，例如立即值）
;-----------------------------------------------------------------------------
Asm_OpSize PROC
    movzx eax, [esi].Operand.kind
    cmp   eax, OPK_REG
    jne   @F
    cmp   [esi].Operand.reg, 8
    mov   eax, 2
    jb    done
    mov   eax, 1
    ret
@@: cmp   eax, OPK_MEM
    jne   @F
    movzx eax, [esi].Operand.psize
    ret
@@: xor   eax, eax
done:
    ret
Asm_OpSize ENDP

;-----------------------------------------------------------------------------
; Asm_CheckForm：EBX = Insn*。依 opForm 檢查運算元，填好 osize。
;-----------------------------------------------------------------------------
Asm_CheckForm PROC
    movzx eax, [ebx].Insn.op
    movzx eax, opForm[eax]
    mov   [ebx].Insn.osize, 0
    cmp   eax, FORM_NONE
    je    fNone
    cmp   eax, FORM_BIN
    je    fBin
    cmp   eax, FORM_XCHG
    je    fBin
    cmp   eax, FORM_UN
    je    fUn
    cmp   eax, FORM_SHIFT
    je    fShift
    cmp   eax, FORM_MOVX
    je    fMovx
    cmp   eax, FORM_LEA
    je    fLea
    cmp   eax, FORM_JUMP
    je    fJump
    cmp   eax, FORM_CALL
    je    fCall
    cmp   eax, FORM_PUSH
    je    fStack
    cmp   eax, FORM_POP
    je    fStack
    cmp   eax, FORM_RET
    je    fRet
    ret                                     ; FORM_PSEUDO

; ---- 沒有運算元 ----
fNone:
    cmp   [ebx].Insn.dst.kind, OPK_NONE
    jne   badOps
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    mov   al, [ebx].Insn.dst.psize         ; MOVSB / MOVSW 的大小
    mov   [ebx].Insn.osize, al
    ret

; ---- dst, src（MOV ADD SUB CMP AND … XCHG）----
fBin:
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps                            ; 目的地只能是暫存器或記憶體
@@: mov   ah, [ebx].Insn.src.kind
    cmp   ah, OPK_REG
    je    @F
    cmp   ah, OPK_MEM
    je    @F
    cmp   ah, OPK_IMM
    jne   badOps
    cmp   [ebx].Insn.op, OP_XCHG
    je    badOps                            ; XCHG 不能用立即值
@@: cmp   al, OPK_MEM
    jne   @F
    cmp   ah, OPK_MEM
    je    badOps                            ; 不能兩個都是記憶體
@@: lea   esi, [ebx].Insn.src
    call  Asm_OpSize
    mov   edx, eax                          ; EDX = src 大小
    lea   esi, [ebx].Insn.dst
    call  Asm_OpSize                        ; EAX = dst 大小
    test  eax, eax
    jnz   @F
    mov   eax, edx
    jmp   haveSize
@@: test  edx, edx
    jz    haveSize
    cmp   eax, edx
    jne   mismatch
haveSize:
    test  eax, eax
    jz    unknown
    mov   [ebx].Insn.osize, al
    ; 8 位元的立即值要在 -128..255 之間
    cmp   eax, 1
    jne   done
    cmp   [ebx].Insn.src.kind, OPK_IMM
    jne   done
    movsx eax, [ebx].Insn.src.val
    cmp   eax, -128
    jl    immRange
    cmp   eax, 255
    jg    immRange
    ret

; ---- 單一運算元 r/m（INC DEC NEG NOT MUL DIV …）----
fUn:
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps
@@: lea   esi, [ebx].Insn.dst
    call  Asm_OpSize
    test  eax, eax
    jz    unknown
    mov   [ebx].Insn.osize, al
    ret

; ---- 位移：r/m, imm 或 CL ----
fShift:
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps
@@: mov   al, [ebx].Insn.src.kind
    cmp   al, OPK_IMM
    je    @F
    cmp   al, OPK_REG
    jne   badOps
    cmp   [ebx].Insn.src.reg, R_CL
    jne   badOps
@@: lea   esi, [ebx].Insn.dst
    call  Asm_OpSize
    test  eax, eax
    jz    unknown
    mov   [ebx].Insn.osize, al
    ret

; ---- MOVZX / MOVSX r16, r/m8 ----
fMovx:
    cmp   [ebx].Insn.dst.kind, OPK_REG
    jne   badOps
    cmp   [ebx].Insn.dst.reg, 8
    jae   mismatch
    mov   al, [ebx].Insn.src.kind
    cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps
@@: lea   esi, [ebx].Insn.src
    call  Asm_OpSize
    test  eax, eax
    jz    unknown
    cmp   eax, 1
    jne   mismatch
    mov   [ebx].Insn.osize, 2
    ret

; ---- LEA r16, mem ----
fLea:
    cmp   [ebx].Insn.dst.kind, OPK_REG
    jne   badOps
    cmp   [ebx].Insn.dst.reg, 8
    jae   mismatch
    cmp   [ebx].Insn.src.kind, OPK_MEM
    jne   badOps
    mov   [ebx].Insn.osize, 2
    ret

; ---- 跳躍、LOOP：標籤；只有 JMP 可以是 16 位元暫存器或記憶體（跳躍表）----
fJump:
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    cmp   [ebx].Insn.dst.kind, OPK_LABEL
    je    done
    cmp   [ebx].Insn.op, OP_JMP
    jne   badOps
    jmp   fIndirect

; ---- RET 或 RET n ----
fRet:
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_NONE
    je    done
    cmp   al, OPK_IMM
    jne   badOps
    ret

; ---- 間接 JMP / CALL：r16 或 WORD 記憶體（沒寫大小就當 WORD）----
fIndirect:
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps
@@: lea   esi, [ebx].Insn.dst
    call  Asm_OpSize
    cmp   eax, 1
    je    mismatch
    mov   [ebx].Insn.osize, 2
    ret

; ---- CALL：標籤（自己寫的 PROC）或內建程序 ----
fCall:
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_LABEL
    je    done
    cmp   al, OPK_BUILTIN
    je    done
    jmp   fIndirect

; ---- PUSH / POP：只有 16 位元 ----
fStack:
    cmp   [ebx].Insn.src.kind, OPK_NONE
    jne   badOps
    mov   al, [ebx].Insn.dst.kind
    cmp   al, OPK_IMM
    jne   @F
    cmp   [ebx].Insn.op, OP_PUSH
    jne   badOps                            ; POP 不能是立即值
    jmp   stackOk
@@: cmp   al, OPK_REG
    je    @F
    cmp   al, OPK_MEM
    jne   badOps
@@: lea   esi, [ebx].Insn.dst
    call  Asm_OpSize
    cmp   eax, 1
    je    mismatch                          ; PUSH AL、PUSH BYTE PTR … 不行
stackOk:
    mov   [ebx].Insn.osize, 2
done:
    ret

badOps:
    ASM_FAIL ASM_BAD_OPERANDS
mismatch:
    ASM_FAIL ASM_SIZE_MISMATCH
unknown:
    ASM_FAIL ASM_SIZE_UNKNOWN
immRange:
    ASM_FAIL ASM_IMM_RANGE
Asm_CheckForm ENDP

END
