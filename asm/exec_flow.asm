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
    cmp   [ebx].Insn.dst.kind, OPK_LABEL
    jne   indirect
    mov   ax, [ebx].Insn.dst.val
    mov   g_state.vip, ax
    ret
indirect:
    call  Flow_Target               ; JMP r16 / JMP WORD PTR [mem]：跳躍表
    mov   g_state.vip, ax
    ret
Exec_JMP ENDP

;-----------------------------------------------------------------------------
; Flow_Target：間接 JMP / CALL 的目標。EBX = Insn*，dst 是 16 位元暫存器或記憶體，
;   裡面的值就是積木 IP（.data 裡寫標籤名稱，例如 table WORD goN, goE …，存的就是 IP）。
;   超出程式範圍 → Bad Instruction。輸出 EAX = 目標 IP。
;-----------------------------------------------------------------------------
Flow_Target PROC
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read
    cmp   ax, g_ninstr
    jae   bad
    ret
bad:
    RAISE FAULT_BAD_INSTR
Flow_Target ENDP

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
; PUSHA / POPA / PUSHF / POPF
;   PUSHA 順序：AX CX DX BX 原本的SP BP SI DI；POPA 反過來、跳過 SP
;   PUSHF 推 g_state.vflags；POPF 彈回時只保留合法的旗標位元（VF_MASK 加 DF）
;-----------------------------------------------------------------------------
Exec_PUSHA PROC
    movzx edi, g_state.regs[R_SP*2] ; 原本的 SP
    xor   esi, esi
next:
    mov   ax, g_state.regs[esi*2]
    cmp   esi, R_SP
    jne   @F
    mov   eax, edi
@@: call  Cpu_Push16
    inc   esi
    cmp   esi, 8
    jb    next
    ret
Exec_PUSHA ENDP

Exec_POPA PROC
    mov   esi, 7
next:
    call  Cpu_Pop16
    cmp   esi, R_SP
    je    @F                        ; 推進去的 SP 丟掉
    mov   g_state.regs[esi*2], ax
@@: dec   esi
    jns   next
    ret
Exec_POPA ENDP

Exec_PUSHF PROC
    mov   ax, g_state.vflags
    call  Cpu_Push16
    ret
Exec_PUSHF ENDP

Exec_POPF PROC
    call  Cpu_Pop16
    and   eax, VF_MASK OR F_DF
    mov   g_state.vflags, ax
    ret
Exec_POPF ENDP

;-----------------------------------------------------------------------------
; IRET：從中斷處理程序回去。彈出返回位址、再彈出旗標（中斷時推的順序反過來），可以再中斷
;-----------------------------------------------------------------------------
Exec_IRET PROC
    call  Cpu_Pop16
    mov   g_state.vip, ax
    call  Cpu_Pop16
    and   eax, VF_MASK OR F_DF
    mov   g_state.vflags, ax
    mov   g_state.inIrq, 0
    ret
Exec_IRET ENDP

;-----------------------------------------------------------------------------
; Cpu_CheckIrq：Core_Step 每一步的最後呼叫。irq: 的關卡時間到了（而且不在中斷裡）：
;   推旗標、推返回位址（下一塊），跳到玩家的 Interrupt PROC。沒寫 Interrupt 就不中斷
;-----------------------------------------------------------------------------
Cpu_CheckIrq PROC USES ecx
    movzx ecx, g_level.irqEvery
    jecxz done
    cmp   g_level.irqIP, 0FFFFh
    je    done
    cmp   g_state.inIrq, 0
    jne   done
    mov   eax, g_state.clocks
    cmp   eax, g_state.irqNext
    jb    done
    mov   ax, g_state.vflags
    call  Cpu_Push16
    mov   ax, g_state.vip
    call  Cpu_Push16
    mov   ax, g_level.irqIP
    mov   g_state.vip, ax
    mov   g_state.inIrq, 1
    mov   eax, g_state.irqNext
@@: add   eax, ecx                  ; 下一次（太慢錯過的就跳過）
    cmp   eax, g_state.clocks
    jbe   @B
    mov   g_state.irqNext, eax
done:
    ret
Cpu_CheckIrq ENDP

;-----------------------------------------------------------------------------
; CALL：機器人內建程序就交給 robot.asm；玩家自己寫的 PROC 就推返回位址再跳
;-----------------------------------------------------------------------------
Exec_CALL PROC
    cmp   [ebx].Insn.dst.kind, OPK_BUILTIN
    je    builtin
    cmp   [ebx].Insn.dst.kind, OPK_LABEL
    je    direct
    call  Flow_Target                       ; CALL r16 / CALL WORD PTR [mem]
    mov   edi, eax
    mov   ax, g_state.vip
    call  Cpu_Push16
    mov   g_state.vip, di
    ret
direct:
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

;-----------------------------------------------------------------------------
; RET / RET n：彈出返回位址，再把 SP 加 n（清掉呼叫前推進去的參數）
;-----------------------------------------------------------------------------
Exec_RET PROC
    call  Cpu_Pop16
    mov   g_state.vip, ax
    cmp   [ebx].Insn.dst.kind, OPK_IMM
    jne   done
    movzx eax, g_state.regs[R_SP*2]
    movzx edx, [ebx].Insn.dst.val
    add   eax, edx
    cmp   eax, MEM_SIZE
    ja    bad
    mov   g_state.regs[R_SP*2], ax
done:
    ret
bad:
    RAISE FAULT_STACK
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
