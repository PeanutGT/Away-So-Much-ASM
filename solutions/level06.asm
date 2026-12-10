; Level 6 — Adder：讀到 CF = 1 為止，輸出總和與平均（需要 DIV）
.data
count WORD 0

.code
main PROC
    call Forward            ; 站上輸入台
    mov  bx, 0              ; BX = 總和
readLoop:
    call ReadInt
    jc   doneRead           ; 讀完了
    add  bx, ax
    inc  count
    jmp  readLoop
doneRead:
    mov  cx, 8
walk:
    call Forward
    loop walk
    mov  ax, bx
    call WriteInt           ; 總和
    mov  dx, 0
    div  count              ; AX = DX:AX / count
    call WriteInt           ; 平均
    exit
main ENDP
