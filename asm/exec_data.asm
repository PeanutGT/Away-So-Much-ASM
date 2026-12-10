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
    NOT_IMPLEMENTED                 ; TODO
Exec_MOVZX ENDP

Exec_MOVSX PROC
    NOT_IMPLEMENTED                 ; TODO
Exec_MOVSX ENDP

;-----------------------------------------------------------------------------
; XCHG：兩邊都讀出來再交換寫回
;-----------------------------------------------------------------------------
Exec_XCHG PROC
    NOT_IMPLEMENTED                 ; TODO
Exec_XCHG ENDP

;-----------------------------------------------------------------------------
; LEA r16, mem：dst = 有效位址（用 Cpu_EA 算，ECX 給 1 就好）
;-----------------------------------------------------------------------------
Exec_LEA PROC
    NOT_IMPLEMENTED                 ; TODO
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
; 字串指令（TODO）
;   大小：osize（MOVSB = 1、MOVSW = 2）
;   來源 mem[SI]、目的 mem[DI]；做完 SI/DI 加減 osize（看虛擬 DF）
;   [ebx].Insn.iflags 有 IF_REP：重複 CX 次；CMPS/SCAS 搭配 IF_REP = REPE、IF_REPNE = REPNE
;   重複多次在遊戲裡仍然算 1 個時脈（或依你們的設計改成每次 1 個時脈）
;   CMPS / SCAS 的旗標可以用 LOAD_VFLAGS + 真的 cmp + SAVE_VFLAGS 取得
;-----------------------------------------------------------------------------
Exec_MOVS PROC
    NOT_IMPLEMENTED
Exec_MOVS ENDP

Exec_CMPS PROC
    NOT_IMPLEMENTED
Exec_CMPS ENDP

Exec_SCAS PROC
    NOT_IMPLEMENTED
Exec_SCAS ENDP

Exec_STOS PROC
    NOT_IMPLEMENTED
Exec_STOS ENDP

Exec_LODS PROC
    NOT_IMPLEMENTED
Exec_LODS ENDP

END
