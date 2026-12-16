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

; ---------------------------------------------------------------- 乘除
; 乘除法的另一個運算元是「隱含」的 AX（和 DX），不能用 ALU2：
;   MUL  r/m8   : AX    = AL * x              MUL  r/m16 : DX:AX = AX * x
;   DIV  r/m8   : AL = AX / x, AH = 餘數        DIV  r/m16 : AX = DX:AX / x, DX = 餘數
;   IMUL / IDIV 同上但有號。
; 寫在指令上的那個運算元 x 放在 dst（組譯器的單一運算元格式 FORM_UN），
; 讀法：movzx ecx, [ebx].Insn.osize / lea esi, [ebx].Insn.dst / call Cpu_Read
; 讀寫 AX、DX：g_state.regs[R_AX*2]、g_state.regs[R_DX*2]
;
; !! DIV/IDIV 一定要「先檢查」再執行真的 div：除以 0 或商放不下時，
; !! 真的 CPU 會丟出例外讓整個遊戲當掉。檢查到就 RAISE FAULT_DIVIDE_ERROR。
;   無號 16 位元：x = 0 或 DX >= x 時商會溢位
;   無號  8 位元：x = 0 或 AH >= x
;   有號：先用 32 位元算出商，再檢查有沒有超出 -32768..32767（或 -128..127）
; MUL/IMUL 的 CF、OF 可以用 LOAD_VFLAGS / SAVE_VFLAGS 包住真的 mul 取得。

;-----------------------------------------------------------------------------
; MUL r/m：無號乘法。乘積放不進低半部（AH 或 DX 不是 0）時 CF = OF = 1。
;   旗標交給真的 mul 算；SF、ZF、AF、PF 在課本上是「未定義」，照真的 CPU 的結果。
;-----------------------------------------------------------------------------
Exec_MUL PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read                  ; EAX = 乘數（已經 zero-extend）
    mov   esi, eax                  ; ESI = 乘數
    movzx eax, g_state.regs[R_AX*2] ; EAX = 原本的 AX
    cmp   ecx, 1
    je    isByte
    ; ---- 16 位元：DX:AX = AX * x ----
    LOAD_VFLAGS
    mul   si                        ; 真的 mul：DX:AX = AX * SI
    SAVE_VFLAGS
    mov   g_state.regs[R_AX*2], ax
    mov   g_state.regs[R_DX*2], dx
    ret
isByte:
    ; ---- 8 位元：AX = AL * x ----
    mov   ecx, esi                  ; CL = 乘數
    LOAD_VFLAGS
    mul   cl                        ; 真的 mul：AX = AL * CL
    SAVE_VFLAGS
    mov   g_state.regs[R_AX*2], ax
    ret
Exec_MUL ENDP

;-----------------------------------------------------------------------------
; IMUL r/m：有號乘法（只有單一運算元的形式）。
;   8 位元：AX = AL * x；16 位元：DX:AX = AX * x
;   乘積放不進低半部（高半部不只是符號延伸）時 CF = OF = 1，交給真的 imul 算。
;-----------------------------------------------------------------------------
Exec_IMUL PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read                  ; EAX = 乘數
    mov   esi, eax
    movzx eax, g_state.regs[R_AX*2]
    cmp   ecx, 1
    je    isByte
    LOAD_VFLAGS
    imul  si                        ; DX:AX = AX * SI（有號）
    SAVE_VFLAGS
    mov   g_state.regs[R_AX*2], ax
    mov   g_state.regs[R_DX*2], dx
    ret
isByte:
    mov   ecx, esi
    LOAD_VFLAGS
    imul  cl                        ; AX = AL * CL（有號）
    SAVE_VFLAGS
    mov   g_state.regs[R_AX*2], ax
    ret
Exec_IMUL ENDP

;-----------------------------------------------------------------------------
; DIV r/m：無號除法（第 6 關 Adder 用來算平均）
;   8 位元 ：AL = AX / x，AH = AX MOD x
;   16 位元：AX = DX:AX / x，DX = DX:AX MOD x
;   除以 0、或商放不下（8 位元 AH >= x、16 位元 DX >= x）→ Divide Error。
;   一定要先檢查再執行真的 div，不然真的 CPU 會丟例外，整個遊戲直接當掉。
;   DIV 之後的旗標在課本上是「未定義」，這裡保持原本的虛擬旗標不變。
;-----------------------------------------------------------------------------
Exec_DIV PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read                  ; EAX = 除數（已經 zero-extend）
    test  eax, eax
    jz    divError                  ; 除以 0
    mov   esi, eax                  ; ESI = 除數
    cmp   ecx, 1
    je    isByte
    ; ---- 16 位元：DX:AX / x ----
    movzx edx, g_state.regs[R_DX*2] ; EDX = 被除數的高半部 DX
    cmp   edx, esi
    jae   divError                  ; DX >= x → 商 > 0FFFFh，放不進 AX
    movzx eax, g_state.regs[R_AX*2] ; EAX = 被除數的低半部 AX
    div   si                        ; 真的 div：AX = DX:AX / SI，DX = 餘數（上面已確定不會溢位）
    mov   g_state.regs[R_AX*2], ax
    mov   g_state.regs[R_DX*2], dx
    ret
isByte:
    ; ---- 8 位元：AX / x ----
    movzx eax, g_state.regs[R_AX*2] ; EAX = 被除數 AX
    movzx edx, ah                   ; EDX = AH
    cmp   edx, esi
    jae   divError                  ; AH >= x → 商 > 0FFh，放不進 AL
    mov   ecx, esi                  ; CL = 除數
    div   cl                        ; 真的 div：AL = AX / CL，AH = 餘數
    mov   g_state.regs[R_AX*2], ax
    ret
divError:
    RAISE FAULT_DIVIDE_ERROR
Exec_DIV ENDP

;-----------------------------------------------------------------------------
; IDIV r/m：有號除法。商往 0 截斷，餘數的正負號跟被除數一樣（跟真的 CPU 一樣）。
;   8 位元 ：AL = AX / x，AH = 餘數       16 位元：AX = DX:AX / x，DX = 餘數
;   先用 32 位元算出商，超出 -128..127 或 -32768..32767 就 Divide Error，
;   不會讓真的 idiv 丟例外。旗標未定義，保持原本的虛擬旗標。
;-----------------------------------------------------------------------------
Exec_IDIV PROC
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read                  ; EAX = 除數（零延伸）
    cmp   ecx, 1
    je    isByte
    movsx esi, ax                   ; ESI = 有號的 16 位元除數
    test  esi, esi
    jz    divError
    movzx eax, g_state.regs[R_DX*2]
    shl   eax, 16
    mov   ax, g_state.regs[R_AX*2]  ; EAX = DX:AX（有號 32 位元）
    cmp   esi, -1
    jne   @F
    neg   eax                       ; ÷ -1：商 = -被除數（-2^31 取負還是 -2^31，下面會判成溢位）
    xor   edx, edx                  ; 餘數 0
    jmp   haveQ
@@: cdq
    idiv  esi                       ; 32 位元除：除數 ≠ 0、≠ -1，不會丟例外
haveQ:
    cmp   eax, -32768
    jl    divError
    cmp   eax, 32767
    jg    divError
    mov   g_state.regs[R_AX*2], ax
    mov   g_state.regs[R_DX*2], dx
    ret
isByte:
    movsx esi, al                   ; ESI = 有號的 8 位元除數
    test  esi, esi
    jz    divError
    movsx eax, g_state.regs[R_AX*2] ; EAX = 有號的 AX
    cdq
    idiv  esi
    cmp   eax, -128
    jl    divError
    cmp   eax, 127
    jg    divError
    mov   ah, dl                    ; AH = 餘數、AL = 商
    mov   g_state.regs[R_AX*2], ax
    ret
divError:
    RAISE FAULT_DIVIDE_ERROR
Exec_IDIV ENDP

;-----------------------------------------------------------------------------
; CBW：AX = AL 有號延伸；CWD：DX:AX = AX 有號延伸。都不改旗標。
;-----------------------------------------------------------------------------
Exec_CBW PROC
    mov   ax, g_state.regs[R_AX*2]
    cbw
    mov   g_state.regs[R_AX*2], ax
    ret
Exec_CBW ENDP

Exec_CWD PROC
    mov   ax, g_state.regs[R_AX*2]
    cwd
    mov   g_state.regs[R_DX*2], dx
    ret
Exec_CWD ENDP

END
