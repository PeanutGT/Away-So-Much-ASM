; earth/reverse - Reverse: reverse the input with the stack (uses a wormhole)
main PROC
    call Forward            ; step onto the input pad
    mov  cx, 0
readLoop:
    call ReadInt
    jc   walk
    push ax
    inc  cx
    jmp  readLoop
walk:
    mov  dx, cx             ; LOOP uses CX, so keep the count in DX
    mov  cx, 6
step:
    call Forward
    loop step
    mov  cx, dx
writeLoop:
    pop  ax
    call WriteInt
    loop writeLoop
    exit
main ENDP
