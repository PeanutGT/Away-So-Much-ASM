; earth/star-map - Star Map: 8 moves, 2 bits each (lowest first): 0 forward, 1 right, 2 left
main PROC
    call Forward            ; step onto the input port
    call ReadInt            ; AX = the whole map
    mov  cx, 8
step:
    mov  bx, ax
    and  bx, 3              ; BX = this move
    cmp  bx, 1
    jne  notRight
    call TurnRight
notRight:
    cmp  bx, 2
    jne  go
    call TurnLeft
go:
    call Forward
    shr  ax, 2              ; next 2 bits
    loop step
    exit
main ENDP
