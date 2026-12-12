; earth/reverse - Reverse: reverse the
; input with the stack (uses a wormhole)
main PROC
    ; step onto the input pad
    call Forward
    mov  cx, 0
readLoop:
    call ReadInt
    jc   walk
    push ax
    inc  cx
    jmp  readLoop
walk:
    ; LOOP uses CX, so keep the count in
    ; DX
    mov  dx, cx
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
