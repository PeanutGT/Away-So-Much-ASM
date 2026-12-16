; =============================================================================
;  cpu.asm — 虛擬 CPU 的心臟：Core_Step（取指令、解碼、執行）與運算元存取
;
;  執行流程（每呼叫一次 Core_Step）：
;    1. 跳過標籤、PROC、ENDP 這些假指令
;    2. 取出 g_code[vip]，vip 先 +1、clocks +1
;    3. 用 opTable 跳到對應的 Exec_ 程序（EBX = 目前的 Insn*）
;    4. World_Tick：病毒、輸送帶前進一個時脈
;    5. 檢查時脈上限
;
;  錯誤處理：任何地方 RAISE FAULT_xxx → Core_Fault 把 ESP 還原成進入 Core_Step
;  時的值，直接跳到 Step_Abort 結束這一步（就像 C 的 longjmp），
;  所以 Exec_ 程序裡不用一層一層檢查錯誤。
; =============================================================================
INCLUDE core.inc

.data
stepEsp DWORD 0

; opcode → 執行程序（順序必須跟 OP_* 編號完全一樣）
opTable LABEL DWORD
    DWORD Exec_Bad, Exec_Bad, Exec_Bad, Exec_Bad                    ; NOP LABEL PROC ENDP
    DWORD Exec_MOV, Exec_MOVZX, Exec_MOVSX, Exec_XCHG, Exec_LEA
    DWORD Exec_ADD, Exec_SUB, Exec_ADC, Exec_SBB, Exec_CMP
    DWORD Exec_INC, Exec_DEC, Exec_NEG, Exec_MUL, Exec_IMUL
    DWORD Exec_DIV, Exec_IDIV, Exec_CBW, Exec_CWD
    DWORD Exec_AND, Exec_OR, Exec_XOR, Exec_NOT, Exec_TEST
    DWORD Exec_SHL, Exec_SHR, Exec_SAR, Exec_ROL, Exec_ROR, Exec_RCL, Exec_RCR
    DWORD Exec_JMP
    DWORD 16 DUP(Exec_Jcc)                                          ; JO … JG
    DWORD Exec_LOOP, Exec_LOOPE, Exec_LOOPNE
    DWORD Exec_PUSH, Exec_POP, Exec_PUSHA, Exec_POPA, Exec_PUSHF, Exec_POPF
    DWORD Exec_CALL, Exec_RET
    DWORD Exec_MOVS, Exec_CMPS, Exec_SCAS, Exec_STOS, Exec_LODS, Exec_CLD, Exec_STD
    DWORD Exec_EXIT, Exec_IRET
opTableEnd LABEL DWORD
.ERRNZ (opTableEnd - opTable) / 4 - OP_COUNT, <opTable must have OP_COUNT entries>

.code
;-----------------------------------------------------------------------------
; Core_Step：執行一塊積木，回傳 EAX = g_state.status
;-----------------------------------------------------------------------------
Core_Step PROC
    push  ebx
    push  esi
    push  edi
    mov   stepEsp, esp

    cmp   g_state.status, ST_RUNNING
    jbe   @F
    jmp   Step_Abort                    ; 已經過關或出錯：什麼都不做
@@: mov   g_state.status, ST_RUNNING
    mov   g_state.lastAddr, 0FFFFh
    mov   al, g_state.rx                ; 記下這個時脈開始時的位置
    mov   g_state.prx, al
    mov   al, g_state.ry
    mov   g_state.pry, al

    ; ---- 取指令 ----
    call  Cpu_SkipPseudo
    movzx eax, g_state.vip
    mov   g_state.curIP, ax
    cmp   ax, g_ninstr
    jb    fetch
    call  Exec_EXIT                     ; 程式跑到最後一塊之後：當作 exit
    jmp   Step_Abort
fetch:
    imul  ebx, eax, SIZEOF Insn
    add   ebx, OFFSET g_code            ; EBX → 目前的 Insn
    inc   g_state.vip                   ; 預設下一塊；跳躍指令會再改掉
    inc   g_state.clocks

    ; ---- 解碼、執行 ----
    movzx eax, (Insn PTR [ebx]).op
    cmp   eax, OP_COUNT
    jb    @F
    xor   eax, eax                      ; 不合法的 opcode → Exec_Bad
@@: call  opTable[eax*4]

    cmp   g_state.status, ST_RUNNING    ; exit 之後就不再前進世界
    jne   Step_Abort

    ; ---- 世界前進一個時脈 ----
    call  World_Tick
    call  Cpu_CheckIrq                  ; 計時中斷（irq: 的關卡）

    ; ---- 時脈上限 ----
    mov   eax, g_state.clocks
    movzx edx, g_level.maxClocks
    cmp   eax, edx
    jbe   @F
    RAISE FAULT_TIMEOUT
@@: call  Cpu_SkipPseudo                ; 讓畫面上的高亮停在下一塊真正的指令

Step_Abort::                            ; Core_Fault 也會跳到這裡
    mov   esp, stepEsp
    movzx eax, g_state.status
    pop   edi
    pop   esi
    pop   ebx
    ret
Core_Step ENDP

;-----------------------------------------------------------------------------
; Core_Fault：AL = FAULT_*。記錄錯誤、停止執行；不會回到呼叫的地方。
;-----------------------------------------------------------------------------
Core_Fault PROC
    mov   g_state.fault, al
    mov   g_state.status, ST_FAULT
    mov   esp, stepEsp
    jmp   Step_Abort
Core_Fault ENDP

Exec_Bad PROC
    RAISE FAULT_BAD_INSTR
Exec_Bad ENDP

;-----------------------------------------------------------------------------
; Cpu_SkipPseudo：vip 往前跳過標籤、PROC、ENDP
;-----------------------------------------------------------------------------
Cpu_SkipPseudo PROC USES eax ebx
again:
    movzx eax, g_state.vip
    cmp   ax, g_ninstr
    jae   done
    imul  ebx, eax, SIZEOF Insn
    cmp   (Insn PTR g_code[ebx]).op, OP_FIRST_REAL
    jae   done
    inc   g_state.vip
    jmp   again
done:
    ret
Cpu_SkipPseudo ENDP

;-----------------------------------------------------------------------------
; Cpu_RegPtr
;   輸入 EAX = 暫存器編號 0–15
;   輸出 EAX = 虛擬暫存器的位址（AH、BH… 指向 word 的高位元組）
;-----------------------------------------------------------------------------
Cpu_RegPtr PROC
    cmp   eax, 8
    jae   byteReg
    lea   eax, g_state.regs[eax*2]                  ; AX…DI
    ret
byteReg:
    sub   eax, 8
    cmp   eax, 4
    jae   highByte
    lea   eax, g_state.regs[eax*2]                  ; AL CL DL BL = 低位元組
    ret
highByte:
    lea   eax, g_state.regs[eax*2 - 8 + 1]          ; AH CH DH BH = (n-4)*2 + 1
    ret
Cpu_RegPtr ENDP

;-----------------------------------------------------------------------------
; Cpu_EA：記憶體運算元的有效位址 = val + reg + idx（16 位元，會繞回）
;   輸入 ESI = Operand*，ECX = 存取大小
;   輸出 EAX = 位址；超出虛擬記憶體就 Invalid Memory
;-----------------------------------------------------------------------------
Cpu_EA PROC USES edx
    movzx eax, [esi].Operand.val
    movzx edx, [esi].Operand.reg
    cmp   dl, REG_NONE
    je    @F
    add   ax, g_state.regs[edx*2]
@@: movzx edx, [esi].Operand.idx
    cmp   dl, REG_NONE
    je    @F
    add   ax, g_state.regs[edx*2]
@@: movzx eax, ax
    lea   edx, [eax+ecx]
    cmp   edx, MEM_SIZE
    jbe   @F
    RAISE FAULT_INVALID_MEMORY
@@: ret
Cpu_EA ENDP

;-----------------------------------------------------------------------------
; Cpu_Read：讀運算元
;   輸入 ESI = Operand*，ECX = 大小（1 或 2）
;   輸出 EAX = 值（零延伸）；其他暫存器不變
;-----------------------------------------------------------------------------
Cpu_Read PROC
    movzx eax, [esi].Operand.kind
    cmp   eax, OPK_REG
    je    readReg
    cmp   eax, OPK_MEM
    je    readMem
    cmp   eax, OPK_IMM
    je    readImm
    RAISE FAULT_BAD_INSTR
readReg:
    movzx eax, [esi].Operand.reg
    call  Cpu_RegPtr
    jmp   readPtr
readMem:
    call  Cpu_EA
    add   eax, OFFSET g_state.mem
readPtr:
    cmp   ecx, 1
    je    @F
    movzx eax, WORD PTR [eax]
    ret
@@: movzx eax, BYTE PTR [eax]
    ret
readImm:
    movzx eax, [esi].Operand.val
    cmp   ecx, 1
    jne   @F
    and   eax, 0FFh
@@: ret
Cpu_Read ENDP

;-----------------------------------------------------------------------------
; Cpu_Write：寫運算元
;   輸入 ESI = Operand*，ECX = 大小，EAX = 值；所有暫存器不變
;-----------------------------------------------------------------------------
Cpu_Write PROC USES edx
    mov   edx, eax
    movzx eax, [esi].Operand.kind
    cmp   eax, OPK_REG
    je    writeReg
    cmp   eax, OPK_MEM
    je    writeMem
    RAISE FAULT_BAD_INSTR
writeReg:
    movzx eax, [esi].Operand.reg
    call  Cpu_RegPtr
    jmp   writePtr
writeMem:
    call  Cpu_EA
    mov   g_state.lastAddr, ax                      ; 記憶體視窗高亮用
    mov   g_state.lastSize, cl
    add   eax, OFFSET g_state.mem
writePtr:
    cmp   ecx, 1
    je    @F
    mov   WORD PTR [eax], dx
    jmp   done
@@: mov   BYTE PTR [eax], dl
done:
    mov   eax, edx
    ret
Cpu_Write ENDP

;-----------------------------------------------------------------------------
; Cpu_Fetch2：雙運算元指令的共同開頭
;   輸入 EBX = Insn*
;   輸出 EAX = dst 的值、EDX = src 的值、ECX = osize
;-----------------------------------------------------------------------------
Cpu_Fetch2 PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.src
    call  Cpu_Read
    mov   edx, eax
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read
    ret
Cpu_Fetch2 ENDP

;-----------------------------------------------------------------------------
; Cpu_WriteDst：EAX 寫回 dst（大小 = osize）
;-----------------------------------------------------------------------------
Cpu_WriteDst PROC USES ecx esi
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Cpu_WriteDst ENDP

;-----------------------------------------------------------------------------
; Cpu_Push16：AX 推進虛擬堆疊。SP 不能低於 .data 的結尾，否則 Stack Fault。
;-----------------------------------------------------------------------------
Cpu_Push16 PROC USES edx
    movzx edx, g_state.regs[R_SP*2]
    sub   edx, 2
    jb    overflow                                  ; SP 原本 < 2
    cmp   dx, g_dataEnd
    jb    overflow                                  ; 會蓋到 .data
    cmp   edx, MEM_SIZE - 2
    ja    overflow                                  ; SP 被改成記憶體外面
    mov   g_state.regs[R_SP*2], dx
    mov   WORD PTR g_state.mem[edx], ax
    mov   g_state.lastAddr, dx
    mov   g_state.lastSize, 2
    ret
overflow:
    RAISE FAULT_STACK
Cpu_Push16 ENDP

;-----------------------------------------------------------------------------
; Cpu_Pop16：從虛擬堆疊彈出到 EAX。堆疊空了就 Stack Fault。
;-----------------------------------------------------------------------------
Cpu_Pop16 PROC USES edx
    movzx edx, g_state.regs[R_SP*2]
    lea   eax, [edx+2]
    cmp   eax, MEM_SIZE
    ja    empty
    movzx eax, WORD PTR g_state.mem[edx]
    add   dx, 2
    mov   g_state.regs[R_SP*2], dx
    ret
empty:
    RAISE FAULT_STACK
Cpu_Pop16 ENDP

END
