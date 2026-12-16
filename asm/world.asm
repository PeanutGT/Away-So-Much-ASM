; =============================================================================
;  world.asm — 地圖工具與世界模擬（病毒、輸送帶、冰面、傳送門、開關）
;
;  時序：每塊積木 = 1 個時脈。Core_Step 執行完積木後呼叫 World_Tick 一次。
;    輸送帶：每 4 個時脈把站在上面的機器人往箭頭方向推一格（前面是牆就不動）
;    病毒  ：每 2 個時脈走一格，碰到牆就掉頭（同一個時脈往回走一格；兩邊都擋住就不動）
;  冰面滑行、輸送帶推動都不耗電，也不算撞牆。
;
;  「擋住」的定義（機器人被推、滑行、病毒移動共用，見 World_Passable）：
;    地圖外、牆、關著的門、密碼鎖。其他格子（開著的門、開關、插槽、終點…）都能進去。
; =============================================================================
INCLUDE core.inc

.data
; 方向 0 上 1 右 2 下 3 左（跟 robot.asm 的表一樣，各自一份比較好讀）
wDirDX SDWORD  0, 1, 0, -1
wDirDY SDWORD -1, 0, 1,  0

.code
;-----------------------------------------------------------------------------
; World_CellIndex：EAX = x、EDX = y → EAX = y*MAP_STRIDE + x；在地圖外回傳 -1
;   「地圖外」看這關實際的大小 g_level.mapW / mapH，不是陣列的容量
;-----------------------------------------------------------------------------
World_CellIndex PROC USES ecx edx
    movzx ecx, g_level.mapW
    cmp   eax, ecx
    jae   outside                   ; 無號比較：負數也會被擋掉
    movzx ecx, g_level.mapH
    cmp   edx, ecx
    jae   outside
    imul  edx, edx, MAP_STRIDE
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
; World_Passable：EAX = x、EDX = y → EAX = 1 可以進去、0 被擋住
;   被擋住 = 地圖外、牆、關著的門、密碼鎖。只改 EAX。
;-----------------------------------------------------------------------------
World_Passable PROC
    call  World_CellIndex
    cmp   eax, -1
    je    blocked
    call  World_TileType
    cmp   eax, T_WALL
    je    blocked
    cmp   eax, T_DOOR
    je    blocked
    cmp   eax, T_LOCK
    je    blocked
    mov   eax, 1
    ret
blocked:
    xor   eax, eax
    ret
World_Passable ENDP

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
; World_OnEnter：機器人剛走進 (rx, ry) 之後呼叫（Forward、輸送帶推動都會呼叫）
;   1. 冰面（第 4 關）：沿著面向一直滑。下一格被擋住就停在冰上；
;      滑進不是冰面的格子就停在那一格。每滑一格都檢查有沒有撞到病毒。
;   2. 停下來的那一格是傳送門（第 9 關）→ World_Portal
;      停下來的那一格是開關（第 7 關）  → World_Switch
;   滑行不耗電、不花時脈。
;-----------------------------------------------------------------------------
World_OnEnter PROC USES eax edx esi edi
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_ICE
    jne   effects
slide:
    call  Bot_FrontXY               ; EAX = 前方 x、EDX = 前方 y
    mov   esi, eax
    mov   edi, edx
    call  World_Passable
    test  eax, eax
    jz    effects                   ; 前面擋住：停在冰上
    mov   eax, esi
    mov   g_state.rx, al
    mov   eax, edi
    mov   g_state.ry, al
    call  World_Reveal              ; 滑過的地方在隱藏地圖上也看得到
    call  World_CheckHit            ; 滑進病毒
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_ICE
    je    slide                     ; 還在冰上：繼續滑
effects:
    call  Bot_HereIndex
    call  World_TileType
    cmp   eax, T_PORTAL
    jne   @F
    call  World_Portal
    ret
@@: cmp   eax, T_SWITCH
    jne   @F
    call  World_Switch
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
    ; 位址 → 座標：x = 位址 MOD MAP_STRIDE，y = 位址 / MAP_STRIDE
    mov   eax, ecx
    xor   edx, edx
    mov   ecx, MAP_STRIDE
    div   ecx                       ; EAX = y，EDX = x
    mov   g_state.rx, dl
    mov   g_state.ry, al
done:
    ret
World_Portal ENDP

;-----------------------------------------------------------------------------
; World_Switch：機器人踩上開關 → 同顏色（高 4 位元）的門全部切換：
;   關著的門（T_DOOR）↔ 開著的門（T_DOOR_OPEN）。每踩一次切換一次。
;-----------------------------------------------------------------------------
World_Switch PROC USES eax ecx edx
    call  Bot_HereIndex
    mov   dl, g_state.map[eax]
    and   dl, 0F0h                  ; DL = 開關的顏色
    xor   ecx, ecx
scanDoors:
    mov   al, g_state.map[ecx]
    mov   ah, al
    and   ah, 0F0h
    cmp   ah, dl
    jne   next                      ; 顏色不一樣
    and   al, TILE_TYPE_MASK
    cmp   al, T_DOOR
    jne   @F
    mov   al, dl                    ; 關 → 開
    or    al, T_DOOR_OPEN
    mov   g_state.map[ecx], al
    jmp   next
@@: cmp   al, T_DOOR_OPEN
    jne   next
    mov   al, dl                    ; 開 → 關
    or    al, T_DOOR
    mov   g_state.map[ecx], al
next:
    inc   ecx
    cmp   ecx, MAP_CELLS
    jb    scanDoors
    ret
World_Switch ENDP

;-----------------------------------------------------------------------------
; World_EnemyAt：EAX = x、EDX = y → EAX = 在那裡的病毒編號，沒有就 -1
;   x、y 在地圖外（負數或太大）也沒關係：不會有病毒在那裡
;-----------------------------------------------------------------------------
World_EnemyAt PROC USES ecx esi
    movzx ecx, g_level.mapW
    cmp   eax, ecx
    jae   none
    movzx ecx, g_level.mapH
    cmp   edx, ecx
    jae   none
    movzx ecx, g_level.nenemies
    xor   esi, esi
scan:
    cmp   esi, ecx
    jae   none
    cmp   (Enemy PTR g_state.enemies[esi*4]).ealive, 0
    je    next
    cmp   (Enemy PTR g_state.enemies[esi*4]).ex, al
    jne   next
    cmp   (Enemy PTR g_state.enemies[esi*4]).ey, dl
    jne   next
    mov   eax, esi
    ret
next:
    inc   esi
    jmp   scan
none:
    mov   eax, -1
    ret
World_EnemyAt ENDP

;-----------------------------------------------------------------------------
; World_CheckHit：機器人和任何病毒在同一格 → Virus Detected
;   「互相交錯而過」不用另外判斷：同一個時脈裡機器人一定先動（積木），病毒後動
;   （World_Tick），所以機器人走進病毒那格時，病毒還在那裡，在 Bot_Forward 就抓到了；
;   病毒走進機器人那格時，在 World_Tick 移動完也會抓到。
;-----------------------------------------------------------------------------
World_CheckHit PROC USES eax edx
    movzx eax, g_state.rx
    movzx edx, g_state.ry
    call  World_EnemyAt
    cmp   eax, -1
    je    @F
    RAISE FAULT_VIRUS
@@: ret
World_CheckHit ENDP

;-----------------------------------------------------------------------------
; World_Tick：每個時脈呼叫一次（在 Core_Step 執行完積木之後）
;   clocks MOD 4 = 0 → 輸送帶推機器人（第 5 關）
;   clocks MOD 2 = 0 → 每隻病毒走一格（第 7 關），走完檢查有沒有碰到機器人
;-----------------------------------------------------------------------------
World_Tick PROC
    call  World_SyncMMIO
    test  BYTE PTR g_state.clocks, 3
    jnz   @F
    call  World_Belt
@@: test  BYTE PTR g_state.clocks, 1
    jnz   @F
    call  World_MoveViruses
@@: ret
World_Tick ENDP

;-----------------------------------------------------------------------------
; World_SyncMMIO：記憶體映射 I/O。顏色 F 的門跟著 WORD [MMIO_DOOR]：不是 0 = 開、0 = 關。
;   機器人站在門上時不關（不然會被關進牆裡）
;-----------------------------------------------------------------------------
World_SyncMMIO PROC USES eax ecx edx
    mov   dl, T_DOOR_OPEN OR MMIO_COLOR
    cmp   WORD PTR g_state.mem[MMIO_DOOR], 0
    jne   @F
    mov   dl, T_DOOR OR MMIO_COLOR
@@: call  Bot_HereIndex              ; [esp] = 機器人那格
    push  eax
    xor   ecx, ecx
scan:
    mov   al, g_state.map[ecx]
    cmp   al, T_DOOR OR MMIO_COLOR
    je    hit
    cmp   al, T_DOOR_OPEN OR MMIO_COLOR
    jne   next
hit:
    cmp   ecx, [esp]
    je    next                      ; 機器人在這格
    mov   g_state.map[ecx], dl
next:
    inc   ecx
    cmp   ecx, MAP_CELLS
    jb    scan
    pop   eax
    ret
World_SyncMMIO ENDP

;-----------------------------------------------------------------------------
; World_Belt：機器人站在輸送帶上 → 往箭頭方向（高 4 位元）推一格
;   前面擋住就不動。推進新格子後一樣會觸發冰面、傳送門、開關。
;-----------------------------------------------------------------------------
World_Belt PROC USES eax ecx edx esi edi
    call  Bot_HereIndex
    movzx ecx, g_state.map[eax]
    mov   eax, ecx
    and   eax, TILE_TYPE_MASK
    cmp   eax, T_BELT
    jne   done
    shr   ecx, 4
    and   ecx, 3                    ; ECX = 箭頭方向
    movzx esi, g_state.rx
    add   esi, wDirDX[ecx*4]        ; ESI = 新 x
    movzx edi, g_state.ry
    add   edi, wDirDY[ecx*4]        ; EDI = 新 y
    mov   eax, esi
    mov   edx, edi
    call  World_Passable
    test  eax, eax
    jz    done                      ; 前面擋住：不動
    mov   eax, esi
    mov   g_state.rx, al
    mov   eax, edi
    mov   g_state.ry, al
    call  World_OnEnter
    call  World_Reveal
    call  World_CheckHit
done:
    ret
World_Belt ENDP

;-----------------------------------------------------------------------------
; World_MoveViruses：每隻活著的病毒往目前方向走一格；
;   前面擋住就掉頭（方向 XOR 2），再試一次往回走；兩邊都擋住就留在原地。
;-----------------------------------------------------------------------------
World_MoveViruses PROC USES eax ecx esi edi
    movzx ecx, g_level.nenemies
    xor   esi, esi
each:
    cmp   esi, ecx
    jae   done
    lea   edi, g_state.enemies[esi*4]       ; EDI → 這隻病毒
    cmp   (Enemy PTR [edi]).ealive, 0
    je    next
    call  Virus_Step
    test  eax, eax
    jnz   next
    xor   (Enemy PTR [edi]).edir, 2         ; 掉頭：上↔下、左↔右
    call  Virus_Step
next:
    inc   esi
    jmp   each
done:
    call  World_CheckHit                    ; 病毒走進機器人那格
    ret
World_MoveViruses ENDP

;-----------------------------------------------------------------------------
; Virus_Step：EDI = Enemy*。往 edir 走一格 → EAX = 1 走成功、0 被擋住（沒動）
;-----------------------------------------------------------------------------
Virus_Step PROC USES ecx edx esi
    movzx ecx, (Enemy PTR [edi]).edir
    movzx esi, (Enemy PTR [edi]).ex
    add   esi, wDirDX[ecx*4]                ; ESI = 新 x
    movzx edx, (Enemy PTR [edi]).ey
    add   edx, wDirDY[ecx*4]                ; EDX = 新 y
    mov   eax, esi
    call  World_Passable                    ; 只改 EAX
    test  eax, eax
    jz    blocked
    mov   eax, esi
    mov   (Enemy PTR [edi]).ex, al
    mov   (Enemy PTR [edi]).ey, dl
    mov   eax, 1
    ret
blocked:
    xor   eax, eax
    ret
Virus_Step ENDP

END
