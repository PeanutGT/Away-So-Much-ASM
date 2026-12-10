; =============================================================================
;  world.asm — 地圖工具與世界模擬（病毒、輸送帶、冰面、傳送門、開關）
;
;  時序：每塊積木 = 1 個時脈。Core_Step 執行完積木後呼叫 World_Tick 一次。
;    輸送帶：每 4 個時脈把站在上面的機器人往箭頭方向推一格（前面是牆就不動）
;    病毒  ：每 2 個時脈走一格，碰到牆就掉頭
;  冰面滑行、輸送帶推動都不耗電，也不算撞牆。
; =============================================================================
INCLUDE core.inc

.code
;-----------------------------------------------------------------------------
; World_CellIndex：EAX = x、EDX = y → EAX = y*MAP_W + x；在地圖外回傳 -1
;-----------------------------------------------------------------------------
World_CellIndex PROC USES edx
    cmp   eax, MAP_W
    jae   outside                   ; 無號比較：負數也會被擋掉
    cmp   edx, MAP_H
    jae   outside
    imul  edx, edx, MAP_W
    add   eax, edx
    ret
outside:
    mov   eax, -1
    ret
World_CellIndex ENDP

;-----------------------------------------------------------------------------
; World_TileType：EAX = 格子位址 → EAX = 格子種類（低 4 位元）
;-----------------------------------------------------------------------------
World_TileType PROC
    movzx eax, g_state.map[eax]
    and   eax, TILE_TYPE_MASK
    ret
World_TileType ENDP

;-----------------------------------------------------------------------------
; World_Reveal：把機器人周圍 3×3 標成看過（隱藏地圖用）
;-----------------------------------------------------------------------------
World_Reveal PROC USES eax ecx edx esi edi
    movzx esi, g_state.rx
    movzx edi, g_state.ry
    mov   ecx, -1                   ; dy
rowLoop:
    mov   edx, -1                   ; dx
colLoop:
    push  edx
    lea   eax, [esi+edx]
    lea   edx, [edi+ecx]
    call  World_CellIndex
    pop   edx
    cmp   eax, -1
    je    @F
    mov   g_state.seen[eax], 1
@@: inc   edx
    cmp   edx, 1
    jle   colLoop
    inc   ecx
    cmp   ecx, 1
    jle   rowLoop
    ret
World_Reveal ENDP

;-----------------------------------------------------------------------------
; World_OnEnter：機器人剛走進 (rx, ry) 之後呼叫
;   傳送門（第 9 關）：見 World_Portal
; TODO：
;   冰面（第 4 關）  ：沿同方向一直滑，停在下一個不是冰面的格子前；滑到牆前就停
;   開關（第 7 關）  ：同顏色（高 4 位元）的 T_DOOR ↔ T_DOOR_OPEN 互換
;   （新的格子效果照傳送門的寫法：先判斷格子種類，再 call 對應的程序）
;-----------------------------------------------------------------------------
World_OnEnter PROC USES eax
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_PORTAL
    jne   @F
    call  World_Portal
@@: ret
World_OnEnter ENDP

;-----------------------------------------------------------------------------
; World_Portal：機器人站在傳送門上 → 從配對的另一個傳送門出來，面向不變
;   配對 = 整個 byte 相同的另一格（種類都是 T_PORTAL、高 4 位元的配對編號也一樣）
;   所以一張地圖可以有好幾對傳送門，用關卡檔的 params 區分（沒寫就是 0 號）。
;   出口那格不會再觸發傳送（不然會在兩個門之間來回跳）。
;   找不到配對就留在原地。傳送不花時脈、不耗電。
;-----------------------------------------------------------------------------
World_Portal PROC USES eax ecx edx esi
    call  Bot_HereIndex
    mov   esi, eax                  ; ESI = 入口的位址
    mov   dl, g_state.map[esi]      ; DL = 入口那格的整個 byte（種類 + 配對編號）
    xor   ecx, ecx                  ; ECX = 正在找的格子
findPair:
    cmp   ecx, MAP_CELLS
    jae   done                      ; 整張地圖找完都沒有：不傳送
    cmp   ecx, esi
    je    next                      ; 跳過入口自己
    cmp   g_state.map[ecx], dl
    je    found
next:
    inc   ecx
    jmp   findPair
found:
    ; 位址 → 座標：x = 位址 MOD MAP_W，y = 位址 / MAP_W
    mov   eax, ecx
    xor   edx, edx
    mov   ecx, MAP_W
    div   ecx                       ; EAX = y，EDX = x
    mov   g_state.rx, dl
    mov   g_state.ry, al
done:
    ret
World_Portal ENDP

;-----------------------------------------------------------------------------
; World_EnemyAt：EAX = x、EDX = y → EAX = 在那裡的病毒編號，沒有就 -1
; TODO（第 7 關）：掃描 g_state.enemies[0 .. g_level.nenemies-1]，看 ealive 和 ex/ey
;-----------------------------------------------------------------------------
World_EnemyAt PROC
    mov   eax, -1
    ret
World_EnemyAt ENDP

;-----------------------------------------------------------------------------
; World_CheckHit：機器人和任何病毒同一格，或這個時脈互相交錯而過 → Virus Detected
; TODO（第 7 關）：交錯 = 病毒新位置 == (prx, pry) 而且病毒舊位置 == (rx, ry)
;-----------------------------------------------------------------------------
World_CheckHit PROC
    ret
World_CheckHit ENDP

;-----------------------------------------------------------------------------
; World_Tick：每個時脈呼叫一次（在 Core_Step 執行完積木之後）
; TODO：
;   g_state.clocks MOD 4 = 0 → 輸送帶推機器人（第 5 關）
;   g_state.clocks MOD 2 = 0 → 每隻病毒走一格（第 7 關），走完呼叫 World_CheckHit
;-----------------------------------------------------------------------------
World_Tick PROC
    ret
World_Tick ENDP

END
