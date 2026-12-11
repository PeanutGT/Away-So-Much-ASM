; dev/adder - Adder: read until CF = 1, then write the sum and the average (needs DIV)
.data
count WORD 0

.code
main PROC
    call Forward            ; step onto the input pad
    mov  bx, 0              ; BX = sum
readLoop:
    call ReadInt
    jc   doneRead           ; no more input
    add  bx, ax
    inc  count
    jmp  readLoop
doneRead:
    mov  cx, 8
walk:
    call Forward
    loop walk
    mov  ax, bx
    call WriteInt           ; sum
    mov  dx, 0
    div  count              ; AX = DX:AX / count
    call WriteInt           ; average
    exit
main ENDP
