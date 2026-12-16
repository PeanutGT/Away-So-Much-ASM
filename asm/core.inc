; =============================================================================
;  core.inc  —  AwaySoMuch 組語核心的共用定義：常數、STRUCT、PROTO、巨集
;
;  !! 這個檔案和 src/shared.h 是「同一份契約」的組語版和 C++ 版。          !!
;  !! 改了這裡的常數或 STRUCT，就一定要同步改 shared.h，反之亦然。          !!
;  程式啟動時 C++ 會用 g_layout（state.asm）比對兩邊的大小，不一致就拒絕執行。
;
;  所有 .asm 檔都只要 INCLUDE core.inc（它會再 INCLUDE Irvine32.inc）。
;  檔案請存成 UTF-8。
; =============================================================================

INCLUDE Irvine32.inc

; ---------------------------------------------------------------- 尺寸
MAP_MAX_W     EQU 32                ; 地圖最大寬（格）；每關實際的寬高在 g_level.mapW / mapH
MAP_MAX_H     EQU 20                ; 地圖最大高（格）
MAP_STRIDE    EQU MAP_MAX_W         ; 一列幾格：位址 = y*MAP_STRIDE + x（不管這關實際多寬）
MAP_CELLS     EQU MAP_MAX_W*MAP_MAX_H   ; 640；實際大小以外的格子都是牆
MEM_SIZE      EQU 1024              ; 虛擬記憶體 0000h–03FFh：.data 從 0 開始放，堆疊從 0400h 往下長
STACK_RESERVE EQU 64                ; .data 最多只能用到 MEM_SIZE - STACK_RESERVE
MAX_INSTR     EQU 256               ; 程式最多幾塊積木（含標籤）
MAX_VARS      EQU 32                ; .data 最多幾個變數
MAX_INIT      EQU 512               ; 所有變數的初始值加起來最多幾個
MAX_LABELS    EQU 64
MAX_ENEMIES   EQU 8
MAX_IO        EQU 32                ; 輸入／期望輸出最多幾個數字

; ---------------------------------------------------------------- 暫存器編號
; 0–7 是 16 位元暫存器，順序跟 x86 機器碼的暫存器編號一樣；8–15 是 8 位元暫存器
R_AX EQU 0
R_CX EQU 1
R_DX EQU 2
R_BX EQU 3
R_SP EQU 4
R_BP EQU 5
R_SI EQU 6
R_DI EQU 7
R_AL EQU 8
R_CL EQU 9
R_DL EQU 10
R_BL EQU 11
R_AH EQU 12
R_CH EQU 13
R_DH EQU 14
R_BH EQU 15
REG_NONE EQU 0FFh
SYM_NONE EQU 0FFh

; ---------------------------------------------------------------- 旗標
; 虛擬 FLAGS 的位元位置跟真的 x86 FLAGS 完全一樣，所以可以直接 popfd 進真的 CPU
F_CF       EQU 0001h
F_PF       EQU 0004h
F_AF       EQU 0010h
F_ZF       EQU 0040h
F_SF       EQU 0080h
F_DF       EQU 0400h
F_OF       EQU 0800h
VF_MASK    EQU F_CF OR F_PF OR F_AF OR F_ZF OR F_SF OR F_OF   ; 08D5h：由算術指令決定的旗標
FLAGS_INIT EQU 0002h                                          ; 真的 x86 FLAGS 的 bit 1 永遠是 1

; ---------------------------------------------------------------- opcode
; 0–3 是「假指令」：Step 會直接跳過，不花時脈
OP_NOP        EQU 0
OP_LABEL      EQU 1     ; dst.val = 標籤編號
OP_PROC       EQU 2     ; dst.val = 標籤編號（程序名稱也是標籤）
OP_ENDP       EQU 3
OP_FIRST_REAL EQU 4
OP_MOV        EQU 4
OP_MOVZX      EQU 5
OP_MOVSX      EQU 6
OP_XCHG       EQU 7
OP_LEA        EQU 8
OP_ADD        EQU 9
OP_SUB        EQU 10
OP_ADC        EQU 11
OP_SBB        EQU 12
OP_CMP        EQU 13
OP_INC        EQU 14
OP_DEC        EQU 15
OP_NEG        EQU 16
OP_MUL        EQU 17
OP_IMUL       EQU 18
OP_DIV        EQU 19
OP_IDIV       EQU 20
OP_CBW        EQU 21
OP_CWD        EQU 22
OP_AND        EQU 23
OP_OR         EQU 24
OP_XOR        EQU 25
OP_NOT        EQU 26
OP_TEST       EQU 27
OP_SHL        EQU 28    ; SAL 也用這個
OP_SHR        EQU 29
OP_SAR        EQU 30
OP_ROL        EQU 31
OP_ROR        EQU 32
OP_RCL        EQU 33
OP_RCR        EQU 34
OP_JMP        EQU 35
OP_JO         EQU 36    ; 36–51：條件跳躍，順序 = x86 條件碼 0–15
OP_JNO        EQU 37
OP_JB         EQU 38    ; = JC  = JNAE
OP_JAE        EQU 39    ; = JNC = JNB
OP_JE         EQU 40    ; = JZ
OP_JNE        EQU 41    ; = JNZ
OP_JBE        EQU 42    ; = JNA
OP_JA         EQU 43    ; = JNBE
OP_JS         EQU 44
OP_JNS        EQU 45
OP_JP         EQU 46    ; = JPE
OP_JNP        EQU 47    ; = JPO
OP_JL         EQU 48    ; = JNGE
OP_JGE        EQU 49    ; = JNL
OP_JLE        EQU 50    ; = JNG
OP_JG         EQU 51    ; = JNLE
OP_LOOP       EQU 52
OP_LOOPE      EQU 53    ; = LOOPZ
OP_LOOPNE     EQU 54    ; = LOOPNZ
OP_PUSH       EQU 55
OP_POP        EQU 56
OP_PUSHA      EQU 57
OP_POPA       EQU 58
OP_PUSHF      EQU 59
OP_POPF       EQU 60
OP_CALL       EQU 61
OP_RET        EQU 62
OP_MOVS       EQU 63    ; MOVSB / MOVSW：osize 決定是 byte 還是 word
OP_CMPS       EQU 64
OP_SCAS       EQU 65
OP_STOS       EQU 66
OP_LODS       EQU 67
OP_CLD        EQU 68
OP_STD        EQU 69
OP_EXIT       EQU 70
OP_IRET       EQU 71
OP_COUNT      EQU 72

; Insn.iflags
IF_REP        EQU 1     ; REP / REPE / REPZ（F3 前綴）
IF_REPNE      EQU 2     ; REPNE / REPNZ（F2 前綴）

; ---------------------------------------------------------------- 運算元
OPK_NONE      EQU 0
OPK_REG       EQU 1     ; reg = 暫存器編號
OPK_IMM       EQU 2     ; val = 立即值；sym/attr 不是 NONE 時代表 OFFSET/TYPE/LENGTHOF/SIZEOF 變數
OPK_MEM       EQU 3     ; 位址 = val + reg + idx（reg、idx 可以是 REG_NONE）；sym = 變數
OPK_LABEL     EQU 4     ; 組譯前 val = 標籤編號，組譯後 val = 目標積木的 IP
OPK_BUILTIN   EQU 5     ; val = 機器人內建程序編號（BI_*）

SYMA_OFFSET   EQU 0
SYMA_TYPE     EQU 1
SYMA_LENGTHOF EQU 2
SYMA_SIZEOF   EQU 3

; ---------------------------------------------------------------- 機器人內建程序
BI_FORWARD    EQU 0
BI_TURNLEFT   EQU 1
BI_TURNRIGHT  EQU 2
BI_SCAN       EQU 3
BI_PICK       EQU 4
BI_DROP       EQU 5
BI_READINT    EQU 6
BI_WRITEINT   EQU 7
BI_READLOCK   EQU 8
BI_UNLOCK     EQU 9
BI_BATTERY    EQU 10
BI_COUNT      EQU 11

; ---------------------------------------------------------------- 執行狀態與錯誤
ST_READY      EQU 0
ST_RUNNING    EQU 1
ST_WON        EQU 2
ST_FAULT      EQU 3

FAULT_NONE           EQU 0
FAULT_COLLISION      EQU 1
FAULT_VIRUS          EQU 2
FAULT_BATTERY_EMPTY  EQU 3
FAULT_ACCESS_DENIED  EQU 4
FAULT_WRONG_OUTPUT   EQU 5
FAULT_INVALID_ACTION EQU 6
FAULT_DIVIDE_ERROR   EQU 7
FAULT_STACK          EQU 8
FAULT_INVALID_MEMORY EQU 9
FAULT_TIMEOUT        EQU 10
FAULT_GOAL_NOT_MET   EQU 11
FAULT_NOT_IMPL       EQU 12     ; 開發中：指令還沒實作
FAULT_BAD_INSTR      EQU 13     ; 不該發生：組譯器漏檢的運算元組合
FAULT_NOT_READY      EQU 14     ; irq: 的關卡：中斷處理程序外面 ReadInt

; Core_Assemble 的回傳值（g_asmError）
ASM_OK              EQU 0
ASM_UNDEF_LABEL     EQU 1
ASM_DUP_LABEL       EQU 2
ASM_SIZE_MISMATCH   EQU 3
ASM_SIZE_UNKNOWN    EQU 4
ASM_BAD_OPERANDS    EQU 5
ASM_DATA_TOO_BIG    EQU 6
ASM_TOO_MANY        EQU 7
ASM_BAD_VAR         EQU 8
ASM_BAD_SYMBOL      EQU 9
ASM_IMM_RANGE       EQU 10
ASM_BAD_ADDRESSING  EQU 11

; ---------------------------------------------------------------- 地圖
; 每格一個 byte：低 4 位元是格子種類（下表），高 4 位元是參數
; （輸送帶方向、門和開關的顏色、傳送門的配對編號、插槽是否已放封包）
TILE_TYPE_MASK EQU 0Fh
T_EMPTY       EQU 0
T_WALL        EQU 1
T_BIT         EQU 2
T_PACKET      EQU 3
T_SLOT        EQU 4
T_EXIT        EQU 5
T_DOOR        EQU 6
T_DOOR_OPEN   EQU 7
T_SWITCH      EQU 8
T_LOCK        EQU 9
T_ICE         EQU 10
T_PORTAL      EQU 11
T_BELT        EQU 12
T_INPUT       EQU 13
T_OUTPUT      EQU 14
T_VIRUS       EQU 15    ; 病毒是實體不是格子；只有 call Scan 看到病毒時會回傳 15
SLOT_FILLED   EQU 10h   ; 插槽已放封包：T_SLOT OR SLOT_FILLED

DIR_UP        EQU 0
DIR_RIGHT     EQU 1
DIR_DOWN      EQU 2
DIR_LEFT      EQU 3

; LevelDef.goal（可以組合）
GOAL_AT_EXIT     EQU 1  ; 執行 exit 時站在終點
GOAL_ALL_BITS    EQU 2  ; 地圖上的資料位元都撿完
GOAL_ALL_PACKETS EQU 4  ; 插槽都放了封包
GOAL_ALL_OUTPUT  EQU 8  ; 期望輸出都輸出完
GOAL_MEM         EQU 16 ; exit 時記憶體 memAddr 起的 nmem 個 WORD = memWant
MMIO_DOOR        EQU 0380h  ; 記憶體映射 I/O：顏色 F 的門接在這個 WORD（不是 0 = 開）
MMIO_COLOR       EQU 0F0h

; LevelDef.lflags
LF_HIDDEN     EQU 1     ; 隱藏地圖
LF_BATTERY    EQU 2     ; 電池關卡
LF_SCAN_DX    EQU 4     ; call Scan 另外把格子參數（高 4 位元）放進 DX

; =============================================================================
;  STRUCT（全部 1 byte 對齊；C++ 那邊用 #pragma pack(1)）
; =============================================================================

Operand STRUCT                      ; 8 bytes
    kind    BYTE ?                  ; 0  OPK_*
    reg     BYTE ?                  ; 1  REG：暫存器；MEM：基底暫存器或 REG_NONE
    idx     BYTE ?                  ; 2  MEM：索引暫存器或 REG_NONE
    sym     BYTE ?                  ; 3  變數編號或 SYM_NONE
    attr    BYTE ?                  ; 4  SYMA_*（IMM 搭配 sym 時）
    psize   BYTE ?                  ; 5  BYTE PTR = 1、WORD PTR = 2、沒寫 = 0
    val     WORD ?                  ; 6  立即值／位移／標籤／內建程序編號
Operand ENDS

Insn STRUCT                        ; 20 bytes，一塊積木 = 一個 Insn
    op      BYTE ?                  ; 0  OP_*
    osize   BYTE ?                  ; 1  運算大小 1 或 2，由 Core_Assemble 決定
    iflags  BYTE ?                  ; 2  IF_*
    ipad    BYTE ?                  ; 3
    dst     Operand <>              ; 4
    src     Operand <>              ; 12
Insn ENDS

VarDecl STRUCT                      ; 12 bytes，.data 的一個變數
    vtype   BYTE ?                  ; 0  1=BYTE 2=SBYTE 3=WORD 4=SWORD
    vsize   BYTE ?                  ; 1  每個元素幾個 byte（1 或 2）
    vcount  WORD ?                  ; 2  元素個數（LENGTHOF）
    vinit   WORD ?                  ; 4  第一個初始值在 g_init 的位置
    vninit  WORD ?                  ; 6  初始值個數；元素 i 的值 = g_init[vinit + i MOD vninit]
    vaddr   WORD ?                  ; 8  在虛擬記憶體的位址，由 Core_Assemble 填
    vpad    WORD ?                  ; 10
VarDecl ENDS

Enemy STRUCT                        ; 4 bytes
    ex      BYTE ?
    ey      BYTE ?
    edir    BYTE ?                  ; 目前移動方向 DIR_*
    ealive  BYTE ?
Enemy ENDS

LevelDef STRUCT                     ; 894 bytes，關卡的初始資料（C++ 讀關卡檔後填進 g_level）
    startX     BYTE ?               ;   0
    startY     BYTE ?               ;   1
    startDir   BYTE ?               ;   2
    lflags     BYTE ?               ;   3  LF_*
    goal       BYTE ?               ;   4  GOAL_*
    nenemies   BYTE ?               ;   5
    ninputs    BYTE ?               ;   6
    noutputs   BYTE ?               ;   7
    lbattery   WORD ?               ;   8
    maxClocks  WORD ?               ;  10
    starBlocks WORD ?               ;  12  積木數 ≤ 這個值拿一顆星
    starClocks WORD ?               ;  14  時脈數 ≤ 這個值拿一顆星
    lockValue  WORD ?               ;  16  call ReadLock 讀到的鎖值
    unlockKey  WORD ?               ;  18  正確密碼（關卡設計者先算好寫在關卡檔）
    mapW       BYTE ?               ;  20  這關地圖實際的寬（1–MAP_MAX_W）
    mapH       BYTE ?               ;  21  這關地圖實際的高（1–MAP_MAX_H）
    lmap       BYTE MAP_CELLS DUP(?)            ;  22
    lenemies   Enemy MAX_ENEMIES DUP(<>)        ; 662
    inputs     WORD MAX_IO DUP(?)               ; 694
    outputs    WORD MAX_IO DUP(?)               ; 758
    memAddr    WORD ?                           ; 822  goal: mem 的起始位址
    nmem       BYTE ?                           ; 824
    mempad     BYTE ?                           ; 825
    memWant    WORD MAX_IO DUP(?)               ; 826
    irqEvery   WORD ?                           ; 890  irq: 每幾個時脈中斷一次（0 = 沒有）
    irqIP      WORD ?                           ; 892  中斷處理程序的積木位置（0FFFFh = 沒寫）
LevelDef ENDS

GameState STRUCT                    ; 2384 bytes；所有「執行中會變」的狀態都在這裡
    ; ---- CPU ----                 ;           Step Back 就是把整個 GameState 存起來再蓋回去
    regs       WORD 8 DUP(?)        ;   0  AX CX DX BX SP BP SI DI
    vip        WORD ?               ;  16  下一塊要執行的積木
    vflags     WORD ?               ;  18  虛擬 FLAGS
    clocks     DWORD ?              ;  20  已經花掉的時脈
    ; ---- 執行狀態 ----
    status     BYTE ?               ;  24  ST_*
    fault      BYTE ?               ;  25  FAULT_*
    curIP      WORD ?               ;  26  上一次執行的積木（出錯時就是出錯的那塊）
    lastAddr   WORD ?               ;  28  上一次寫入的記憶體位址（畫面高亮用），0FFFFh = 沒有
    lastSize   BYTE ?               ;  30
    stars      BYTE ?               ;  31
    ; ---- 機器人 ----
    rx         BYTE ?               ;  32
    ry         BYTE ?               ;  33
    rdir       BYTE ?               ;  34  DIR_*
    holding    BYTE ?               ;  35  1 = 手上有封包
    bitsGot    WORD ?               ;  36
    battery    WORD ?               ;  38
    ; ---- 世界 ----
    inPos      WORD ?               ;  40  下一個要讀的輸入
    outPos     WORD ?               ;  42  已經輸出幾個
    slotsLeft  WORD ?               ;  44  還沒放封包的插槽數
    prx        BYTE ?               ;  46  這個時脈開始時機器人的位置（判定和病毒交錯用）
    pry        BYTE ?               ;  47
    map        BYTE MAP_CELLS DUP(?)            ;  48  目前的地圖（門開關、寶石被撿走都改這裡）
    seen       BYTE MAP_CELLS DUP(?)            ; 688  隱藏地圖：1 = 已經看過
    enemies    Enemy MAX_ENEMIES DUP(<>)        ; 1328
    mem        BYTE MEM_SIZE DUP(?)             ; 1360  虛擬記憶體
    irqNext    DWORD ?                          ; 2384  下一次中斷的時脈
    inIrq      BYTE ?                           ; 2388  1 = 在中斷處理程序裡
    irqpad     BYTE 3 DUP(?)                    ; 2389
GameState ENDS

; =============================================================================
;  全域資料（定義在 state.asm）
; =============================================================================
EXTERNDEF g_state:GameState         ; 目前狀態
EXTERNDEF g_level:LevelDef          ; 目前關卡
EXTERNDEF g_code:Insn              ; 程式：Insn 陣列，MAX_INSTR 個
EXTERNDEF g_vars:VarDecl            ; .data 變數，MAX_VARS 個
EXTERNDEF g_init:WORD               ; 變數初始值，MAX_INIT 個
EXTERNDEF g_labelIP:WORD            ; 標籤編號 → 積木 IP，由 Core_Assemble 填
EXTERNDEF g_ninstr:WORD
EXTERNDEF g_nvars:WORD
EXTERNDEF g_ninit:WORD
EXTERNDEF g_nlabels:WORD
EXTERNDEF g_asmError:BYTE           ; Core_Assemble 的錯誤碼
EXTERNDEF g_asmErrIP:WORD           ; 出錯的積木（0FFFFh = 在 .data）
EXTERNDEF g_blockCount:WORD         ; 指令積木數（評分用；標籤和 PROC/ENDP 不算）
EXTERNDEF g_dataEnd:WORD            ; .data 結束位址（堆疊不能長過這裡）

; =============================================================================
;  程序
; =============================================================================
; ---- 給 C++ 呼叫的介面（stdcall、沒有參數，結果放在 EAX 或共用資料）----
Core_Assemble   PROTO               ; state.asm 以外最重要的入口：解析標籤、配置 .data、檢查運算元
Core_Reset      PROTO               ; 依 g_level 和 .data 初始值把 g_state 重設成第 0 個時脈
Core_Step       PROTO               ; 執行一塊積木 + 世界前進一個時脈，回傳 status
Core_DumpState  PROTO               ; 用 Irvine32 在主控台印出 CPU 狀態（除錯用）

; ---- cpu.asm ----
Core_Fault      PROTO               ; AL = FAULT_*；不會回來
Cpu_SkipPseudo  PROTO
Cpu_RegPtr      PROTO               ; EAX = 暫存器編號 → EAX = 指向虛擬暫存器的位址
Cpu_EA          PROTO               ; ESI = Operand*，ECX = 大小 → EAX = 有效位址
Cpu_Read        PROTO               ; ESI = Operand*，ECX = 大小 → EAX = 值
Cpu_Write       PROTO               ; ESI = Operand*，ECX = 大小，EAX = 值
Cpu_Fetch2      PROTO               ; EBX = Insn* → EAX = dst 值、EDX = src 值、ECX = osize
Cpu_WriteDst    PROTO               ; EBX = Insn*，EAX = 值 → 寫回 dst
Cpu_Push16      PROTO               ; AX = 值
Cpu_Pop16       PROTO               ; → EAX = 值
Exec_Bad        PROTO

; ---- 每個 opcode 一個 Exec_ 程序：EBX = 目前的 Insn*（不可改），其他暫存器可以隨便用 ----
Exec_MOV  PROTO
Exec_MOVZX PROTO
Exec_MOVSX PROTO
Exec_XCHG PROTO
Exec_LEA  PROTO
Exec_ADD  PROTO
Exec_SUB  PROTO
Exec_ADC  PROTO
Exec_SBB  PROTO
Exec_CMP  PROTO
Exec_INC  PROTO
Exec_DEC  PROTO
Exec_NEG  PROTO
Exec_MUL  PROTO
Exec_IMUL PROTO
Exec_DIV  PROTO
Exec_IDIV PROTO
Exec_CBW  PROTO
Exec_CWD  PROTO
Exec_AND  PROTO
Exec_OR   PROTO
Exec_XOR  PROTO
Exec_NOT  PROTO
Exec_TEST PROTO
Exec_SHL  PROTO
Exec_SHR  PROTO
Exec_SAR  PROTO
Exec_ROL  PROTO
Exec_ROR  PROTO
Exec_RCL  PROTO
Exec_RCR  PROTO
Exec_JMP  PROTO
Exec_Jcc  PROTO
Exec_LOOP PROTO
Exec_LOOPE PROTO
Exec_LOOPNE PROTO
Exec_PUSH PROTO
Exec_POP  PROTO
Exec_PUSHA PROTO
Exec_POPA PROTO
Exec_PUSHF PROTO
Exec_IRET PROTO
Cpu_CheckIrq PROTO               ; 計時中斷：時間到就推旗標和返回位址，跳到 Interrupt
Exec_POPF PROTO
Exec_CALL PROTO
Exec_RET  PROTO
Exec_MOVS PROTO
Exec_CMPS PROTO
Exec_SCAS PROTO
Exec_STOS PROTO
Exec_LODS PROTO
Exec_CLD  PROTO
Exec_STD  PROTO
Exec_EXIT PROTO

; ---- robot.asm ----
Bot_Dispatch    PROTO               ; EAX = BI_*
Bot_FrontXY     PROTO               ; → EAX = 前方 x、EDX = 前方 y（可能在地圖外）
Bot_HereIndex   PROTO               ; → EAX = 機器人所在格子的位址
Bot_Forward     PROTO
Bot_TurnLeft    PROTO
Bot_TurnRight   PROTO
Bot_Scan        PROTO
Bot_Pick        PROTO
Bot_Drop        PROTO
Bot_ReadInt     PROTO
Bot_WriteInt    PROTO
Bot_ReadLock    PROTO
Bot_Unlock      PROTO
Bot_Battery     PROTO

; ---- world.asm ----
World_CellIndex PROTO               ; EAX = x、EDX = y → EAX = 位址，地圖外 = -1
World_TileType  PROTO               ; EAX = 位址 → EAX = 格子種類
World_Reveal    PROTO               ; 隱藏地圖：顯示機器人周圍 3×3
World_OnEnter   PROTO               ; 機器人走進新格子後：冰面、傳送門、開關
World_EnemyAt   PROTO               ; EAX = x、EDX = y → EAX = 病毒編號或 -1
World_CheckHit  PROTO               ; 機器人和病毒同格或交錯 → Virus Detected
World_Tick      PROTO               ; 每個時脈：病毒、輸送帶

; ---- goal.asm ----
Goal_Check      PROTO               ; → EAX = 1 目標達成
Goal_CalcStars  PROTO               ; 設定 g_state.stars

; =============================================================================
;  巨集
; =============================================================================

; RAISE FAULT_xxx：觸發 CPU 例外。程式停在目前這塊積木，直接回到 Core_Step 的結尾。
RAISE MACRO code:REQ
    mov   al, code
    call  Core_Fault
ENDM

; 還沒實作的指令先放這個；跑到的時候會顯示 Not Implemented
NOT_IMPLEMENTED MACRO
    RAISE FAULT_NOT_IMPL
ENDM

; ---------------------------------------------------------------------------
;  旗標的祕訣：我們不自己算 CF/ZF/SF/OF，而是讓「真的 CPU」算。
;    LOAD_VFLAGS：把虛擬旗標載入真的 EFLAGS（只動 VF_MASK 那幾個位元）
;    接著用真的 x86 指令對 16/8 位元暫存器做運算
;    SAVE_VFLAGS：把真的 EFLAGS 存回虛擬旗標
;  因為先載入了舊值，INC 不改 CF、ADC 讀 CF 這些細節都會自動正確。
;  兩個巨集都不改任何一般暫存器；中間只能放不改旗標的指令（MOV、LEA、PUSH、POP、JMP）。
; ---------------------------------------------------------------------------
LOAD_VFLAGS MACRO
    push  eax
    push  edx
    pushfd
    pop   eax
    and   eax, NOT VF_MASK
    movzx edx, g_state.vflags
    and   edx, VF_MASK
    or    eax, edx
    push  eax
    popfd
    pop   edx
    pop   eax
ENDM

SAVE_VFLAGS MACRO
    pushfd
    push  eax
    push  edx
    mov   eax, [esp+8]
    and   eax, VF_MASK
    movzx edx, g_state.vflags
    and   edx, NOT VF_MASK
    or    edx, eax
    mov   g_state.vflags, dx
    pop   edx
    pop   eax
    lea   esp, [esp+4]
ENDM

; ALU2 add, 1   →  dst = dst add src，更新旗標，寫回（第二個參數 0 = 不寫回，給 CMP、TEST）
ALU2 MACRO opc:REQ, writeback:REQ
    LOCAL isByte, done
    call  Cpu_Fetch2                ; EAX = dst、EDX = src、ECX = osize
    cmp   ecx, 1
    je    isByte
    LOAD_VFLAGS
    opc ax, dx
    SAVE_VFLAGS
    jmp   done
isByte:
    LOAD_VFLAGS
    opc al, dl
    SAVE_VFLAGS
done:
  IF writeback
    call  Cpu_WriteDst
  ENDIF
ENDM

; ALU1 inc   →  dst = inc dst
ALU1 MACRO opc:REQ
    LOCAL isByte, done
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read
    cmp   ecx, 1
    je    isByte
    LOAD_VFLAGS
    opc ax
    SAVE_VFLAGS
    jmp   done
isByte:
    LOAD_VFLAGS
    opc al
    SAVE_VFLAGS
done:
    call  Cpu_Write                 ; ESI 還是指向 dst
ENDM

; SHIFT2 shl  →  dst = dst shl count（count 是立即值或 CL）
SHIFT2 MACRO opc:REQ
    LOCAL isByte, done
    mov   ecx, 1
    lea   esi, [ebx].Insn.src
    call  Cpu_Read                  ; 次數一律當 byte 讀（CL 或立即值）
    mov   edx, eax
    movzx ecx, [ebx].Insn.osize
    lea   esi, [ebx].Insn.dst
    call  Cpu_Read                  ; EAX = dst
    push  ecx
    cmp   ecx, 1
    mov   ecx, edx                  ; CL = 次數（MOV 不改旗標）
    je    isByte
    LOAD_VFLAGS
    opc ax, cl
    SAVE_VFLAGS
    jmp   done
isByte:
    LOAD_VFLAGS
    opc al, cl
    SAVE_VFLAGS
done:
    pop   ecx
    call  Cpu_Write                 ; ESI 還是指向 dst
ENDM
