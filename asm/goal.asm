; =============================================================================
;  goal.asm — 過關判定與星星
; =============================================================================
INCLUDE core.inc

.code
;-----------------------------------------------------------------------------
; Goal_Check：EAX = 1 代表 g_level.goal 裡的每個條件都達成
;-----------------------------------------------------------------------------
Goal_Check PROC USES ecx edx
    movzx edx, g_level.goal

    test  edx, GOAL_AT_EXIT                 ; 站在終點
    jz    @F
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_EXIT
    jne   notMet
@@:
    test  edx, GOAL_ALL_BITS                ; 地圖上沒有資料位元了
    jz    bitsOk
    xor   ecx, ecx
scanBits:
    mov   al, g_state.map[ecx]
    and   al, TILE_TYPE_MASK
    cmp   al, T_BIT
    je    notMet
    inc   ecx
    cmp   ecx, MAP_CELLS
    jb    scanBits
bitsOk:
    test  edx, GOAL_ALL_PACKETS             ; 插槽都放了封包
    jz    @F
    cmp   g_state.slotsLeft, 0
    jne   notMet
@@:
    test  edx, GOAL_ALL_OUTPUT              ; 期望輸出都輸出完
    jz    @F
    movzx eax, g_state.outPos
    movzx ecx, g_level.noutputs
    cmp   eax, ecx
    jb    notMet
@@:
    test  edx, GOAL_MEM                     ; 記憶體 memAddr 起的每個 WORD = memWant
    jz    memOk
    movzx ecx, g_level.nmem
memLoop:
    jecxz memOk
    dec   ecx
    movzx eax, g_level.memAddr
    lea   eax, [eax+ecx*2]
    cmp   eax, MEM_SIZE - 2
    ja    notMet
    push  edx
    mov   dx, WORD PTR g_state.mem[eax]
    cmp   dx, g_level.memWant[ecx*2]
    pop   edx
    jne   notMet
    jmp   memLoop
memOk:
    mov   eax, 1
    ret
notMet:
    xor   eax, eax
    ret
Goal_Check ENDP

;-----------------------------------------------------------------------------
; Goal_CalcStars：過關 1 顆；積木數 ≤ 目標 1 顆；時脈數 ≤ 目標 1 顆
;-----------------------------------------------------------------------------
Goal_CalcStars PROC USES eax edx
    mov   dl, 1
    mov   ax, g_blockCount
    cmp   ax, g_level.starBlocks
    ja    @F
    inc   dl
@@: mov   eax, g_state.clocks
    push  edx
    movzx edx, g_level.starClocks
    cmp   eax, edx
    pop   edx
    ja    @F
    inc   dl
@@: mov   g_state.stars, dl
    ret
Goal_CalcStars ENDP

END
