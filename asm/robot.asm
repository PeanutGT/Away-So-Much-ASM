; =============================================================================
;  robot.asm — 機器人的 11 個內建程序（BI_COUNT；玩家用 call Forward 這樣呼叫）
;
;  跟 Irvine32 一樣：參數和回傳值都放在虛擬暫存器，只改動規格表寫到的暫存器和旗標。
;  失敗時 RAISE FAULT_xxx。
;  注意：名字一律加 Bot_ 前綴，因為 Irvine32 已經有 ReadInt、WriteInt 了。
; =============================================================================
INCLUDE core.inc

.data
botTable DWORD Bot_Forward, Bot_TurnLeft, Bot_TurnRight, Bot_Scan, Bot_Pick, Bot_Drop
         DWORD Bot_ReadInt, Bot_WriteInt, Bot_ReadLock, Bot_Unlock, Bot_Battery
botTableEnd LABEL DWORD
.ERRNZ (botTableEnd - botTable) / 4 - BI_COUNT, <botTable must have BI_COUNT entries>

; 方向 0 上 1 右 2 下 3 左
dirDX SDWORD  0, 1, 0, -1
dirDY SDWORD -1, 0, 1,  0

.code
;-----------------------------------------------------------------------------
; Bot_Dispatch：EAX = BI_*（Exec_CALL 已檢查範圍）
;-----------------------------------------------------------------------------
Bot_Dispatch PROC
    jmp   botTable[eax*4]           ; 被呼叫的程序 ret 時直接回到 Exec_CALL
Bot_Dispatch ENDP

;-----------------------------------------------------------------------------
; Bot_FrontXY：EAX = 前方 x、EDX = 前方 y（有號，可能在地圖外）
;-----------------------------------------------------------------------------
Bot_FrontXY PROC USES ecx
    movzx ecx, g_state.rdir
    movzx eax, g_state.rx
    add   eax, dirDX[ecx*4]
    movzx edx, g_state.ry
    add   edx, dirDY[ecx*4]
    ret
Bot_FrontXY ENDP

;-----------------------------------------------------------------------------
; Bot_HereIndex：EAX = 機器人所在格子的位址
;-----------------------------------------------------------------------------
Bot_HereIndex PROC USES edx
    movzx eax, g_state.rx
    movzx edx, g_state.ry
    call  World_CellIndex
    ret
Bot_HereIndex ENDP

;-----------------------------------------------------------------------------
; call Forward：往面向的方向走一格
;   電池關卡：電量 0 → Battery Empty，否則耗 1 電
;   前方是地圖外、牆、關著的門、密碼門 → Collision
;-----------------------------------------------------------------------------
Bot_Forward PROC
    test  g_level.lflags, LF_BATTERY
    jz    @F
    cmp   g_state.battery, 0
    jne   @F
    RAISE FAULT_BATTERY_EMPTY
@@:
    call  Bot_FrontXY
    mov   esi, eax                  ; ESI = 新 x
    mov   edi, edx                  ; EDI = 新 y
    call  World_CellIndex
    cmp   eax, -1
    je    crash
    call  World_TileType
    cmp   eax, T_WALL
    je    crash
    cmp   eax, T_DOOR
    je    crash
    cmp   eax, T_LOCK
    je    crash

    test  g_level.lflags, LF_BATTERY
    jz    @F
    dec   g_state.battery
@@:
    mov   eax, esi
    mov   g_state.rx, al
    mov   eax, edi
    mov   g_state.ry, al
    call  World_OnEnter             ; 冰面、傳送門、開關（world.asm）
    call  World_Reveal
    call  World_CheckHit            ; 走進病毒
    ret
crash:
    RAISE FAULT_COLLISION
Bot_Forward ENDP

;-----------------------------------------------------------------------------
; call TurnLeft / call TurnRight
;-----------------------------------------------------------------------------
Bot_TurnLeft PROC
    mov   al, g_state.rdir
    add   al, 3
    and   al, 3
    mov   g_state.rdir, al
    ret
Bot_TurnLeft ENDP

Bot_TurnRight PROC
    mov   al, g_state.rdir
    inc   al
    and   al, 3
    mov   g_state.rdir, al
    ret
Bot_TurnRight ENDP

;-----------------------------------------------------------------------------
; call Scan：AX = 前方一格的格子種類（地圖外當作牆，病毒 = 15）
;            關卡有 flags: scandx 時，DX = 那一格的參數（高 4 位元；病毒、地圖外 = 0）
;-----------------------------------------------------------------------------
Bot_Scan PROC
    call  Bot_FrontXY
    mov   esi, eax
    mov   edi, edx
    call  World_EnemyAt
    cmp   eax, -1
    je    noVirus
    mov   eax, T_VIRUS
    jmp   done
noVirus:
    mov   eax, esi
    mov   edx, edi
    call  World_CellIndex
    cmp   eax, -1
    jne   inside
    mov   eax, T_WALL
    jmp   done
inside:
    mov   g_state.seen[eax], 1      ; 掃描過的格子在隱藏地圖上會顯示
    movzx edx, g_state.map[eax]
    shr   edx, 4                    ; 高 4 位元：輸送帶方向、門／開關顏色、傳送門配對、插槽已放
    mov   edi, edx
    call  World_TileType
    jmp   haveType
done:
    xor   edi, edi                  ; 病毒、地圖外：參數 = 0
haveType:
    mov   g_state.regs[R_AX*2], ax
    test  g_level.lflags, LF_SCAN_DX
    jz    @F                        ; 舊關卡：只改 AX，不動 DX（玩家的程式可能把東西放在 DX）
    mov   g_state.regs[R_DX*2], di
@@: ret
Bot_Scan ENDP

;-----------------------------------------------------------------------------
; call Pick：撿起腳下的資料位元（不限量）或封包（一次一個）
;-----------------------------------------------------------------------------
Bot_Pick PROC
    call  Bot_HereIndex
    mov   edi, eax
    call  World_TileType
    cmp   eax, T_BIT
    je    pickBit
    cmp   eax, T_PACKET
    je    pickPacket
    RAISE FAULT_INVALID_ACTION
pickBit:
    inc   g_state.bitsGot
    mov   g_state.map[edi], T_EMPTY
    ret
pickPacket:
    cmp   g_state.holding, 0
    je    @F
    RAISE FAULT_INVALID_ACTION      ; 手上已經有封包
@@: mov   g_state.holding, 1
    mov   g_state.map[edi], T_EMPTY
    ret
Bot_Pick ENDP

;-----------------------------------------------------------------------------
; call Drop：拿著封包、站在空的插槽上 → 放進插槽；
;            站在空地（T_EMPTY）上 → 封包放在地上（變回 P，之後可以再 Pick）
;-----------------------------------------------------------------------------
Bot_Drop PROC
    cmp   g_state.holding, 0
    je    invalid
    call  Bot_HereIndex
    mov   edi, eax
    mov   al, g_state.map[edi]
    cmp   al, T_EMPTY
    je    onFloor
    cmp   al, T_SLOT                ; 已放封包的插槽是 T_SLOT OR SLOT_FILLED，不會相等
    jne   invalid
    mov   g_state.map[edi], T_SLOT OR SLOT_FILLED
    mov   g_state.holding, 0
    dec   g_state.slotsLeft
    ret
onFloor:
    mov   g_state.map[edi], T_PACKET
    mov   g_state.holding, 0
    ret
invalid:
    RAISE FAULT_INVALID_ACTION
Bot_Drop ENDP

;-----------------------------------------------------------------------------
; call ReadInt：站在輸入台。AX = 下一個數字、CF = 0；讀完了 CF = 1
;-----------------------------------------------------------------------------
Bot_ReadInt PROC
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_INPUT
    je    @F
    RAISE FAULT_INVALID_ACTION
@@: cmp   g_level.irqEvery, 0       ; irq: 的關卡：資料只在中斷的時候到
    je    @F
    cmp   g_state.inIrq, 0
    jne   @F
    RAISE FAULT_NOT_READY
@@: movzx eax, g_state.inPos
    movzx edx, g_level.ninputs
    cmp   eax, edx
    jb    @F
    or    g_state.vflags, F_CF      ; 沒有數字了
    ret
@@: mov   dx, g_level.inputs[eax*2]
    mov   g_state.regs[R_AX*2], dx
    inc   g_state.inPos
    and   g_state.vflags, NOT F_CF
    ret
Bot_ReadInt ENDP

;-----------------------------------------------------------------------------
; call WriteInt：站在輸出台。輸出 AX，跟期望值不同就 Wrong Output
;-----------------------------------------------------------------------------
Bot_WriteInt PROC
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_OUTPUT
    je    @F
    RAISE FAULT_INVALID_ACTION
@@: movzx eax, g_state.outPos
    movzx edx, g_level.noutputs
    cmp   eax, edx
    jae   wrong                     ; 已經輸出夠多了
    mov   dx, g_level.outputs[eax*2]
    cmp   dx, g_state.regs[R_AX*2]
    jne   wrong
    inc   g_state.outPos
    ret
wrong:
    RAISE FAULT_WRONG_OUTPUT
Bot_WriteInt ENDP

;-----------------------------------------------------------------------------
; Bot_FrontLock（內部用）：前方那格必須是密碼鎖 → EDI = 那格的位址
;   前方是地圖外、或不是 T_LOCK → Invalid Action
;-----------------------------------------------------------------------------
Bot_FrontLock PROC
    call  Bot_FrontXY               ; EAX = 前方 x、EDX = 前方 y
    call  World_CellIndex
    cmp   eax, -1
    je    notLock                   ; 前方是地圖外
    mov   edi, eax
    call  World_TileType
    cmp   eax, T_LOCK
    jne   notLock
    ret
notLock:
    RAISE FAULT_INVALID_ACTION
Bot_FrontLock ENDP

;-----------------------------------------------------------------------------
; call ReadLock：面向密碼鎖。AX = 鎖值（g_level.lockValue）
;   只改 AX，不改旗標
;-----------------------------------------------------------------------------
Bot_ReadLock PROC
    call  Bot_FrontLock
    mov   ax, g_level.lockValue
    mov   g_state.regs[R_AX*2], ax
    ret
Bot_ReadLock ENDP

;-----------------------------------------------------------------------------
; call Unlock：面向密碼鎖，AX = 密碼
;   AX = g_level.unlockKey → 前方的鎖變成打開的門（T_DOOR_OPEN，高 4 位元的參數保留），
;                            之後就能 Forward 走過去
;   密碼不對 → Access Denied
;   不改任何暫存器和旗標
;-----------------------------------------------------------------------------
Bot_Unlock PROC
    call  Bot_FrontLock             ; EDI = 鎖的位址
    mov   ax, g_state.regs[R_AX*2]
    cmp   ax, g_level.unlockKey
    jne   denied
    mov   al, g_state.map[edi]
    and   al, 0F0h                  ; 保留高 4 位元（顏色參數）
    or    al, T_DOOR_OPEN
    mov   g_state.map[edi], al
    ret
denied:
    RAISE FAULT_ACCESS_DENIED
Bot_Unlock ENDP

;-----------------------------------------------------------------------------
; call Battery：AX = 剩餘電量（只有電池關卡能用）
;-----------------------------------------------------------------------------
Bot_Battery PROC
    test  g_level.lflags, LF_BATTERY
    jnz   @F
    RAISE FAULT_INVALID_ACTION
@@: mov   ax, g_state.battery
    mov   g_state.regs[R_AX*2], ax
    ret
Bot_Battery ENDP

END
