; =============================================================================
;  exec_data.asm — 資料傳送與字串指令
;  EBX = 目前的 Insn*（不可改）。其他暫存器可以隨便用。
; =============================================================================
INCLUDE core.inc

.code
;-----------------------------------------------------------------------------
; MOV dst, src：不改旗標
;-----------------------------------------------------------------------------
Exec_MOV PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.src
    call  Cpu_Read
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Exec_MOV ENDP

;-----------------------------------------------------------------------------
; MOVZX / MOVSX r16, r/m8（Core_Assemble 已經保證 dst 是 16 位元暫存器、src 是 8 位元）
; 做法：ECX = 1 讀 src → 零延伸或 movsx 延伸 → ECX = 2 寫 dst
;-----------------------------------------------------------------------------
Exec_MOVZX PROC
    mov   ecx, 1
    lea   esi, [ebx].Insn.src
    call  Cpu_Read                  ; EAX = 8 位元的值（已經零延伸）
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Exec_MOVZX ENDP

Exec_MOVSX PROC
    mov   ecx, 1
    lea   esi, [ebx].Insn.src
    call  Cpu_Read
    movsx eax, al                   ; 有號延伸
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Exec_MOVSX ENDP

;-----------------------------------------------------------------------------
; XCHG：兩邊都讀出來再交換寫回。
;   有記憶體運算元時先寫記憶體那邊：位址要用「交換前」的暫存器算（例如 xchg bx, [bx]）
;-----------------------------------------------------------------------------
Exec_XCHG PROC
    call  Cpu_Fetch2                ; EAX = dst、EDX = src、ECX = osize
    mov   edi, eax                  ; EDI = 原本的 dst
    cmp   [ebx].Insn.src.kind, OPK_MEM
    je    srcFirst
    mov   eax, edx
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write                 ; dst = 原本的 src
    mov   eax, edi
    lea   esi, [ebx].Insn.src
    call  Cpu_Write                 ; src = 原本的 dst
    ret
srcFirst:
    mov   eax, edi
    lea   esi, [ebx].Insn.src
    call  Cpu_Write                 ; [mem] = 原本的 dst
    mov   eax, edx
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write                 ; dst = 原本的 [mem]
    ret
Exec_XCHG ENDP

;-----------------------------------------------------------------------------
; LEA r16, mem：dst = 有效位址（用 Cpu_EA 算，ECX 給 1 就好）
;-----------------------------------------------------------------------------
Exec_LEA PROC
    mov   ecx, 1
    lea   esi, [ebx].Insn.src
    call  Cpu_EA                    ; EAX = 有效位址（不讀記憶體）
    mov   ecx, 2
    lea   esi, [ebx].Insn.dst
    call  Cpu_Write
    ret
Exec_LEA ENDP

;-----------------------------------------------------------------------------
; CLD / STD：只改虛擬 DF（不可以動真的 CPU 的 DF）
;-----------------------------------------------------------------------------
Exec_CLD PROC
    and   g_state.vflags, NOT F_DF
    ret
Exec_CLD ENDP

Exec_STD PROC
    or    g_state.vflags, F_DF
    ret
Exec_STD ENDP

;-----------------------------------------------------------------------------
; 字串指令：MOVS / CMPS / SCAS / STOS / LODS（B = 1 byte、W = 2 bytes，看 osize）
;   來源 mem[SI]、目的 mem[DI]；做完 SI / DI 加 osize（DF = 0，CLD）或減 osize（DF = 1，STD）
;   REP 前綴（[ebx].Insn.iflags）：CX = 0 就什麼都不做；否則做一次、CX - 1，
;   還要繼續的話把 vip 退回這一塊，下一個時脈再做一次。
;   所以 REP 每處理一個元素算 1 個時脈（跟 1 積木 = 1 時脈的規則一樣，世界照常前進），
;   但只算 1 塊積木。CMPS / SCAS：REPE 在 ZF = 0 時停、REPNE 在 ZF = 1 時停。
;-----------------------------------------------------------------------------

; STR_BEGIN：有 REP 而且 CX = 0 → 這一塊什麼都不做
STR_BEGIN MACRO
    LOCAL go
    test  [ebx].Insn.iflags, IF_REP OR IF_REPNE
    jz    go
    cmp   g_state.regs[R_CX*2], 0
    jne   go
    ret
go:
ENDM

; STR_END 0 / 1：有 REP 就 CX - 1，還要繼續就讓同一塊積木下一個時脈再跑。
;   參數 1 = CMPS / SCAS，另外看 ZF（REPE / REPNE）
STR_END MACRO zcond:REQ
    LOCAL done, isRepne, again
    test  [ebx].Insn.iflags, IF_REP OR IF_REPNE
    jz    done
    dec   g_state.regs[R_CX*2]      ; DEC 只改真的旗標，不動虛擬旗標
    jz    done
  IF zcond
    test  [ebx].Insn.iflags, IF_REPNE
    jnz   isRepne
    test  g_state.vflags, F_ZF
    jz    done                      ; REPE：不相等就停
    jmp   again
isRepne:
    test  g_state.vflags, F_ZF
    jnz   done                      ; REPNE：相等就停
  ENDIF
again:
    dec   g_state.vip               ; 同一塊積木，下一個時脈再做一次
done:
ENDM

;-----------------------------------------------------------------------------
; Str_Addr：EDX = R_SI 或 R_DI，ECX = 大小 → EAX = 那個暫存器指的位址（超出虛擬記憶體就 Invalid Memory）
;-----------------------------------------------------------------------------
Str_Addr PROC USES edx
    movzx eax, g_state.regs[edx*2]
    lea   edx, [eax+ecx]
    cmp   edx, MEM_SIZE
    jbe   @F
    RAISE FAULT_INVALID_MEMORY
@@: ret
Str_Addr ENDP

;-----------------------------------------------------------------------------
; Str_Next：EDX = R_SI 或 R_DI，ECX = 大小 → 那個暫存器往前（DF = 0）或往後（DF = 1）移 ECX
;-----------------------------------------------------------------------------
Str_Next PROC
    test  g_state.vflags, F_DF
    jnz   back
    add   g_state.regs[edx*2], cx
    ret
back:
    sub   g_state.regs[edx*2], cx
    ret
Str_Next ENDP

;-----------------------------------------------------------------------------
; MOVS：mem[DI] = mem[SI]
;-----------------------------------------------------------------------------
Exec_MOVS PROC
    STR_BEGIN
    movzx ecx, [ebx].Insn.osize
    mov   edx, R_SI
    call  Str_Addr
    mov   esi, eax
    mov   edx, R_DI
    call  Str_Addr
    mov   edi, eax
    cmp   ecx, 1
    je    isByte
    mov   ax, WORD PTR g_state.mem[esi]
    mov   WORD PTR g_state.mem[edi], ax
    jmp   moved
isByte:
    mov   al, g_state.mem[esi]
    mov   g_state.mem[edi], al
moved:
    mov   g_state.lastAddr, di      ; 記憶體視窗高亮用
    mov   g_state.lastSize, cl
    mov   edx, R_SI
    call  Str_Next
    mov   edx, R_DI
    call  Str_Next
    STR_END 0
    ret
Exec_MOVS ENDP

;-----------------------------------------------------------------------------
; CMPS：比較 mem[SI] 和 mem[DI]（旗標跟 cmp [si], [di] 一樣）
;-----------------------------------------------------------------------------
Exec_CMPS PROC
    STR_BEGIN
    movzx ecx, [ebx].Insn.osize
    mov   edx, R_SI
    call  Str_Addr
    mov   esi, eax
    mov   edx, R_DI
    call  Str_Addr
    mov   edi, eax
    cmp   ecx, 1
    je    isByte
    mov   ax, WORD PTR g_state.mem[esi]
    mov   dx, WORD PTR g_state.mem[edi]
    LOAD_VFLAGS
    cmp   ax, dx
    SAVE_VFLAGS
    jmp   compared
isByte:
    mov   al, g_state.mem[esi]
    mov   dl, g_state.mem[edi]
    LOAD_VFLAGS
    cmp   al, dl
    SAVE_VFLAGS
compared:
    mov   edx, R_SI
    call  Str_Next
    mov   edx, R_DI
    call  Str_Next
    STR_END 1
    ret
Exec_CMPS ENDP

;-----------------------------------------------------------------------------
; SCAS：比較 AL / AX 和 mem[DI]（旗標跟 cmp ax, [di] 一樣）
;-----------------------------------------------------------------------------
Exec_SCAS PROC
    STR_BEGIN
    movzx ecx, [ebx].Insn.osize
    mov   edx, R_DI
    call  Str_Addr
    mov   edi, eax
    mov   ax, g_state.regs[R_AX*2]
    cmp   ecx, 1
    je    isByte
    mov   dx, WORD PTR g_state.mem[edi]
    LOAD_VFLAGS
    cmp   ax, dx
    SAVE_VFLAGS
    jmp   compared
isByte:
    mov   dl, g_state.mem[edi]
    LOAD_VFLAGS
    cmp   al, dl
    SAVE_VFLAGS
compared:
    mov   edx, R_DI
    call  Str_Next
    STR_END 1
    ret
Exec_SCAS ENDP

;-----------------------------------------------------------------------------
; STOS：mem[DI] = AL / AX
;-----------------------------------------------------------------------------
Exec_STOS PROC
    STR_BEGIN
    movzx ecx, [ebx].Insn.osize
    mov   edx, R_DI
    call  Str_Addr
    mov   edi, eax
    mov   ax, g_state.regs[R_AX*2]
    cmp   ecx, 1
    je    isByte
    mov   WORD PTR g_state.mem[edi], ax
    jmp   stored
isByte:
    mov   g_state.mem[edi], al
stored:
    mov   g_state.lastAddr, di
    mov   g_state.lastSize, cl
    mov   edx, R_DI
    call  Str_Next
    STR_END 0
    ret
Exec_STOS ENDP

;-----------------------------------------------------------------------------
; LODS：AL / AX = mem[SI]（LODSB 只改 AL，AH 不變）
;-----------------------------------------------------------------------------
Exec_LODS PROC
    STR_BEGIN
    movzx ecx, [ebx].Insn.osize
    mov   edx, R_SI
    call  Str_Addr
    mov   esi, eax
    cmp   ecx, 1
    je    isByte
    mov   ax, WORD PTR g_state.mem[esi]
    mov   g_state.regs[R_AX*2], ax
    jmp   loaded
isByte:
    mov   al, g_state.mem[esi]
    mov   BYTE PTR g_state.regs[R_AX*2], al
loaded:
    mov   edx, R_SI
    call  Str_Next
    STR_END 0
    ret
Exec_LODS ENDP

END
