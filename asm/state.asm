; =============================================================================
;  state.asm — 所有共用資料，以及 Core_Reset
;  C++ 透過 shared.h 的 extern "C" 直接讀寫這裡的變數。
; =============================================================================
INCLUDE core.inc

.data
g_state      GameState <>
g_level      LevelDef  <>
g_code       Insn     MAX_INSTR DUP(<>)
g_vars       VarDecl   MAX_VARS  DUP(<>)
g_init       WORD      MAX_INIT  DUP(0)
g_labelIP    WORD      MAX_LABELS DUP(0FFFFh)
g_ninstr     WORD 0
g_nvars      WORD 0
g_ninit      WORD 0
g_nlabels    WORD 0
g_asmError   BYTE 0
g_asmErrIP   WORD 0FFFFh
g_blockCount WORD 0
g_dataEnd    WORD 0

; C++ 啟動時拿這張表跟 sizeof/offsetof 比對（順序要跟 CheckCoreLayout 一樣）
PUBLIC g_layout
g_layout     DWORD SIZEOF GameState, SIZEOF LevelDef, SIZEOF Insn, SIZEOF VarDecl
             DWORD OP_COUNT, MAP_CELLS, MEM_SIZE, BI_COUNT
             DWORD GameState.mem, LevelDef.inputs, MAP_STRIDE, LevelDef.lmap

.code
;-----------------------------------------------------------------------------
; Core_Reset
;   依照 g_level 和已組譯好的 .data（g_vars、g_init）把 g_state 重設。
;   必須在 Core_Assemble 成功之後呼叫。
;-----------------------------------------------------------------------------
Core_Reset PROC USES ebx ecx edx esi edi
    LOCAL varIdx:DWORD, elem:DWORD

    ; ---- 1. 整個 g_state 清成 0 ----
    cld
    mov   edi, OFFSET g_state
    mov   ecx, SIZEOF GameState
    xor   eax, eax
    rep   stosb

    ; ---- 2. CPU ----
    mov   g_state.regs[R_SP*2], MEM_SIZE        ; 堆疊從記憶體最頂端往下長
    mov   g_state.vflags, FLAGS_INIT
    mov   g_state.lastAddr, 0FFFFh
    mov   g_state.status, ST_READY
    movzx eax, g_level.irqEvery
    mov   g_state.irqNext, eax                  ; 第一次中斷

    ; ---- 3. 機器人 ----
    mov   al, g_level.startX
    mov   g_state.rx, al
    mov   g_state.prx, al
    mov   al, g_level.startY
    mov   g_state.ry, al
    mov   g_state.pry, al
    mov   al, g_level.startDir
    mov   g_state.rdir, al
    mov   ax, g_level.lbattery
    mov   g_state.battery, ax

    ; ---- 4. 地圖，順便數插槽 ----
    mov   esi, OFFSET g_level.lmap
    mov   edi, OFFSET g_state.map
    mov   ecx, MAP_CELLS
    rep   movsb

    xor   ecx, ecx
    xor   edx, edx                              ; 插槽數
count_slots:
    mov   al, g_state.map[ecx]
    and   al, TILE_TYPE_MASK
    cmp   al, T_SLOT
    jne   @F
    inc   edx
@@: inc   ecx
    cmp   ecx, MAP_CELLS
    jb    count_slots
    mov   g_state.slotsLeft, dx

    ; ---- 5. 病毒 ----
    mov   esi, OFFSET g_level.lenemies
    mov   edi, OFFSET g_state.enemies
    mov   ecx, SIZEOF Enemy * MAX_ENEMIES
    rep   movsb

    ; ---- 6. 隱藏地圖：不是隱藏關卡就全部看得到 ----
    mov   edi, OFFSET g_state.seen
    mov   ecx, MAP_CELLS
    mov   al, 1
    test  g_level.lflags, LF_HIDDEN
    jz    @F
    xor   al, al
@@: rep   stosb
    call  World_Reveal

    ; ---- 7. .data 變數的初始值寫進虛擬記憶體 ----
    mov   varIdx, 0
next_var:
    mov   eax, varIdx
    cmp   ax, g_nvars
    jae   vars_done
    imul  ebx, eax, SIZEOF VarDecl
    add   ebx, OFFSET g_vars                    ; EBX → VarDecl
    mov   elem, 0
next_elem:
    mov   eax, elem
    cmp   ax, [ebx].VarDecl.vcount
    jae   var_done
    ; 值 = g_init[vinit + elem MOD vninit]
    movzx ecx, [ebx].VarDecl.vninit
    test  ecx, ecx
    jz    var_done                              ; 沒有初始值（不該發生）
    xor   edx, edx
    div   ecx                                   ; EDX = elem MOD vninit
    movzx eax, [ebx].VarDecl.vinit
    add   eax, edx
    movzx edx, g_init[eax*2]                    ; EDX = 值
    ; 位址 = vaddr + elem * vsize
    movzx eax, [ebx].VarDecl.vsize
    imul  eax, elem
    movzx ecx, [ebx].VarDecl.vaddr
    add   eax, ecx
    cmp   [ebx].VarDecl.vsize, 1
    jne   is_word
    mov   g_state.mem[eax], dl
    jmp   @F
is_word:
    mov   WORD PTR g_state.mem[eax], dx
@@: inc   elem
    jmp   next_elem
var_done:
    inc   varIdx
    jmp   next_var
vars_done:

    ; ---- 8. IP 停在第一塊真正的指令上 ----
    mov   g_state.vip, 0
    call  Cpu_SkipPseudo
    ret
Core_Reset ENDP

END
