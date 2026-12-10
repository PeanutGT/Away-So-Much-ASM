; =============================================================================
;  debug.asm — Core_DumpState：用 Irvine32 在主控台印出虛擬 CPU 的狀態
;  CoreTest -v 每執行一步就呼叫一次；遊戲本體按 F11 也會印一次。
;  （Irvine32 用 WriteConsole 輸出，所以要在真的主控台視窗才看得到）
;
;  範例輸出：
;  [0003]  clk=4  AX=0005 BX=0000 CX=0000 DX=0000 SI=0000 DI=0000 BP=0000 SP=0400  CF=0 ZF=0 SF=0 OF=0  bot=(4,3) dir=1
; =============================================================================
INCLUDE core.inc

.data
sIP     BYTE "[", 0
sClk    BYTE "]  clk=", 0
sRegName BYTE "AX", 0, "CX", 0, "DX", 0, "BX", 0, "SP", 0, "BP", 0, "SI", 0, "DI", 0
dumpOrder DWORD R_AX, R_BX, R_CX, R_DX, R_SI, R_DI, R_BP, R_SP   ; 照課本習慣的順序印
sEq     BYTE "=", 0
sSp     BYTE " ", 0
sFlagName BYTE "CF", 0, "ZF", 0, "SF", 0, "OF", 0
flagBits  DWORD F_CF, F_ZF, F_SF, F_OF
sBot    BYTE " bot=(", 0
sComma  BYTE ",", 0
sDir    BYTE ") dir=", 0

.code
Core_DumpState PROC USES eax ebx ecx edx esi
    ; [IP]
    mov   edx, OFFSET sIP
    call  WriteString
    movzx eax, g_state.curIP
    mov   ebx, 2
    call  WriteHexB
    mov   edx, OFFSET sClk
    call  WriteString
    mov   eax, g_state.clocks
    call  WriteDec

    ; 暫存器
    xor   esi, esi
regLoop:
    mov   edx, OFFSET sSp
    call  WriteString
    mov   ecx, dumpOrder[esi*4]             ; 暫存器編號
    lea   edx, sRegName[ecx + ecx*2]        ; 每個名字 3 bytes（含 0）
    call  WriteString
    mov   edx, OFFSET sEq
    call  WriteString
    movzx eax, g_state.regs[ecx*2]
    mov   ebx, 2
    call  WriteHexB
    inc   esi
    cmp   esi, 8
    jb    regLoop

    ; 旗標
    xor   esi, esi
flagLoop:
    mov   edx, OFFSET sSp
    call  WriteString
    lea   edx, sFlagName[esi + esi*2]
    call  WriteString
    mov   edx, OFFSET sEq
    call  WriteString
    movzx eax, g_state.vflags
    test  eax, flagBits[esi*4]
    mov   al, '0'
    jz    @F
    mov   al, '1'
@@: call  WriteChar
    inc   esi
    cmp   esi, 4
    jb    flagLoop

    ; 機器人
    mov   edx, OFFSET sBot
    call  WriteString
    movzx eax, g_state.rx
    call  WriteDec
    mov   edx, OFFSET sComma
    call  WriteString
    movzx eax, g_state.ry
    call  WriteDec
    mov   edx, OFFSET sDir
    call  WriteString
    movzx eax, g_state.rdir
    call  WriteDec
    call  Crlf
    ret
Core_DumpState ENDP

END
