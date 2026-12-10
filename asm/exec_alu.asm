; =============================================================================
;  exec_alu.asm — 算術、邏輯、位移指令
;
;  大部分指令都用 core.inc 的 ALU1 / ALU2 / SHIFT2 巨集：
;  它們把虛擬旗標載入真的 CPU，直接執行真的 x86 指令，再把旗標存回來。
;  所以 CF、ZF、SF、OF 的規則跟課本完全一樣，不用自己算。
;
;  EBX = 目前的 Insn*（不可改）。其他暫存器可以隨便用。
; =============================================================================
INCLUDE core.inc

.code
; ---------------------------------------------------------------- 加減與比較
Exec_ADD PROC
    ALU2 add, 1
    ret
Exec_ADD ENDP

Exec_SUB PROC
    ALU2 sub, 1
    ret
Exec_SUB ENDP

Exec_ADC PROC
    ALU2 adc, 1                     ; LOAD_VFLAGS 已經把虛擬 CF 放進真的 CF
    ret
Exec_ADC ENDP

Exec_SBB PROC
    ALU2 sbb, 1
    ret
Exec_SBB ENDP

Exec_CMP PROC
    ALU2 cmp, 0                     ; 只改旗標，不寫回
    ret
Exec_CMP ENDP

Exec_INC PROC
    ALU1 inc                        ; INC 不改 CF：因為先載入了舊旗標，自動正確
    ret
Exec_INC ENDP

Exec_DEC PROC
    ALU1 dec
    ret
Exec_DEC ENDP

Exec_NEG PROC
    ALU1 neg
    ret
Exec_NEG ENDP

; ---------------------------------------------------------------- 邏輯
Exec_AND PROC
    ALU2 and, 1
    ret
Exec_AND ENDP

Exec_OR PROC
    ALU2 or, 1
    ret
Exec_OR ENDP

Exec_XOR PROC
    ALU2 xor, 1
    ret
Exec_XOR ENDP

Exec_TEST PROC
    ALU2 test, 0
    ret
Exec_TEST ENDP

Exec_NOT PROC
    ALU1 not                        ; NOT 不改任何旗標
    ret
Exec_NOT ENDP

; ---------------------------------------------------------------- 位移與旋轉
Exec_SHL PROC
    SHIFT2 shl
    ret
Exec_SHL ENDP

Exec_SHR PROC
    SHIFT2 shr
    ret
Exec_SHR ENDP

Exec_SAR PROC
    SHIFT2 sar
    ret
Exec_SAR ENDP

Exec_ROL PROC
    SHIFT2 rol
    ret
Exec_ROL ENDP

Exec_ROR PROC
    SHIFT2 ror
    ret
Exec_ROR ENDP

Exec_RCL PROC
    SHIFT2 rcl
    ret
Exec_RCL ENDP

Exec_RCR PROC
    SHIFT2 rcr
    ret
Exec_RCR ENDP

; ---------------------------------------------------------------- 乘除（TODO）
; 乘除法的運算元是「隱含」的，不能用 ALU2：
;   MUL  r/m8   : AX    = AL * src            MUL  r/m16 : DX:AX = AX * src
;   DIV  r/m8   : AL = AX / src, AH = 餘數      DIV  r/m16 : AX = DX:AX / src, DX = 餘數
;   IMUL / IDIV 同上但有號。
; 讀 src：movzx ecx, [ebx].Insn.osize / lea esi, [ebx].Insn.src / call Cpu_Read
; 讀寫 AX、DX：g_state.regs[R_AX*2]、g_state.regs[R_DX*2]
;
; !! DIV/IDIV 一定要「先檢查」再執行真的 div：除以 0 或商放不下時，
; !! 真的 CPU 會丟出例外讓整個遊戲當掉。檢查到就 RAISE FAULT_DIVIDE_ERROR。
;   無號 16 位元：src = 0 或 DX >= src 時商會溢位
;   無號  8 位元：src = 0 或 AH >= src
;   有號：先用 32 位元算出商，再檢查有沒有超出 -32768..32767（或 -128..127）
; MUL/IMUL 的 CF、OF 可以用 LOAD_VFLAGS / SAVE_VFLAGS 包住真的 mul 取得。

Exec_MUL PROC
    NOT_IMPLEMENTED                 ; TODO(第 8 關)
Exec_MUL ENDP

Exec_IMUL PROC
    NOT_IMPLEMENTED                 ; TODO
Exec_IMUL ENDP

Exec_DIV PROC
    NOT_IMPLEMENTED                 ; TODO(第 6 關)
Exec_DIV ENDP

Exec_IDIV PROC
    NOT_IMPLEMENTED                 ; TODO
Exec_IDIV ENDP

Exec_CBW PROC
    NOT_IMPLEMENTED                 ; TODO：AX = AL 有號延伸（真的 cbw 就可以）
Exec_CBW ENDP

Exec_CWD PROC
    NOT_IMPLEMENTED                 ; TODO：DX:AX = AX 有號延伸
Exec_CWD ENDP

END
