; =============================================================================
;  exec_flow.asm — 跳躍、迴圈、堆疊、程序呼叫、exit
;  EBX = 目前的 Insn*（不可改）。其他暫存器可以隨便用。
;  進到這裡時 g_state.vip 已經是「下一塊」；跳躍就是把 vip 改成目標。
;  OPK_LABEL 運算元的 val 已經被 Core_Assemble 換成目標積木的 IP。
; =============================================================================
INCLUDE core.inc

.code
;-----------------------------------------------------------------------------
; JMP label
;-----------------------------------------------------------------------------
Exec_JMP PROC
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
    ret
Exec_JMP ENDP

;-----------------------------------------------------------------------------
; Jcc label：16 個條件跳躍共用。
; 把虛擬旗標載入真的 CPU，再用「真的」條件跳躍判斷，所以 JA/JG/JL… 的規則
; 跟課本一模一樣。opcode - OP_JO 剛好就是 x86 的條件碼 0–15。
;-----------------------------------------------------------------------------
Exec_Jcc PROC
    movzx eax, [ebx].Insn.op
    sub   eax, OP_JO
    LOAD_VFLAGS
    jmp   jccTable[eax*4]           ; 間接 JMP 不會改旗標
cc_o::  jo    Jcc_Taken
        ret
cc_no:: jno   Jcc_Taken
        ret
cc_b::  jb    Jcc_Taken
        ret
cc_ae:: jae   Jcc_Taken
        ret
cc_e::  je    Jcc_Taken
        ret
cc_ne:: jne   Jcc_Taken
        ret
cc_be:: jbe   Jcc_Taken
        ret
cc_a::  ja    Jcc_Taken
        ret
cc_s::  js    Jcc_Taken
        ret
cc_ns:: jns   Jcc_Taken
        ret
cc_p::  jp    Jcc_Taken
        ret
cc_np:: jnp   Jcc_Taken
        ret
cc_l::  jl    Jcc_Taken
        ret
cc_ge:: jge   Jcc_Taken
        ret
cc_le:: jle   Jcc_Taken
        ret
cc_g::  jg    Jcc_Taken
        ret
Jcc_Taken::
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
    ret
Exec_Jcc ENDP

.data
jccTable DWORD cc_o, cc_no, cc_b, cc_ae, cc_e, cc_ne, cc_be, cc_a
         DWORD cc_s, cc_ns, cc_p, cc_np, cc_l, cc_ge, cc_le, cc_g
.code

;-----------------------------------------------------------------------------
; LOOP label：CX = CX - 1；CX ≠ 0 就跳。不改旗標。
;-----------------------------------------------------------------------------
Exec_LOOP PROC
    dec   g_state.regs[R_CX*2]
    jz    @F
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
@@: ret
Exec_LOOP ENDP

;-----------------------------------------------------------------------------
; LOOPE = LOOPZ、LOOPNE = LOOPNZ（第 7 關）：CX = CX - 1；CX ≠ 0 而且
;   ZF = 1（LOOPZ）／ZF = 0（LOOPNZ）才跳。ZF 是前一個 CMP / TEST 留下的，LOOP 本身不改旗標。
;-----------------------------------------------------------------------------
Exec_LOOPE PROC
    dec   g_state.regs[R_CX*2]              ; 跟 LOOP 一樣先減 CX（DEC 不會動到虛擬旗標）
    jz    @F                                ; CX = 0：不跳
    test  g_state.vflags, F_ZF
    jz    @F                                ; ZF = 0：不跳
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
@@: ret
Exec_LOOPE ENDP

Exec_LOOPNE PROC
    dec   g_state.regs[R_CX*2]
    jz    @F                                ; CX = 0：不跳
    test  g_state.vflags, F_ZF
    jnz   @F                                ; ZF = 1：不跳
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
@@: ret
Exec_LOOPNE ENDP

;-----------------------------------------------------------------------------
; PUSH / POP（只有 16 位元，Core_Assemble 已檢查）
;-----------------------------------------------------------------------------
Exec_PUSH PROC
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read
    call  Cpu_Push16
    ret
Exec_PUSH ENDP

Exec_POP PROC
    call  Cpu_Pop16
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Exec_POP ENDP

;-----------------------------------------------------------------------------
; PUSHA / POPA / PUSHF / POPF（TODO）
;   PUSHA 順序：AX CX DX BX 原本的SP BP SI DI；POPA 反過來、跳過 SP
;   PUSHF 推 g_state.vflags；POPF 彈回時只保留合法的旗標位元
;-----------------------------------------------------------------------------
Exec_PUSHA PROC
    NOT_IMPLEMENTED
Exec_PUSHA ENDP

Exec_POPA PROC
    NOT_IMPLEMENTED
Exec_POPA ENDP

Exec_PUSHF PROC
    NOT_IMPLEMENTED
Exec_PUSHF ENDP

Exec_POPF PROC
    NOT_IMPLEMENTED
Exec_POPF ENDP

;-----------------------------------------------------------------------------
; CALL：機器人內建程序就交給 robot.asm；玩家自己寫的 PROC 就推返回位址再跳
;-----------------------------------------------------------------------------
Exec_CALL PROC
    cmp   [ebx].Insn.dst.kind, OPK_BUILTIN
    je    builtin
    mov   ax, g_state.vip                   ; 返回位址 = 下一塊積木
    call  Cpu_Push16
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
    ret
builtin:
    movzx eax, [ebx].Insn.dst.val
    cmp   eax, BI_COUNT
    jae   bad
    call  Bot_Dispatch
    ret
bad:
    RAISE FAULT_BAD_INSTR
Exec_CALL ENDP

Exec_RET PROC
    call  Cpu_Pop16
    mov   g_state.vip, ax
    ret
Exec_RET ENDP

;-----------------------------------------------------------------------------
; exit：檢查關卡目標。達成 → 過關並算星星；沒達成 → Goal Not Met
;-----------------------------------------------------------------------------
Exec_EXIT PROC
    call  Goal_Check
    test  eax, eax
    jnz   won
    RAISE FAULT_GOAL_NOT_MET
won:
    mov   g_state.status, ST_WON
    call  Goal_CalcStars
    ret
Exec_EXIT ENDP

END
