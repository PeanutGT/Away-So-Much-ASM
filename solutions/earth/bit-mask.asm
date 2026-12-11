; earth/bit-mask - Bit Mask: split one number into four 2-bit moves
main PROC
    call Forward            ; onto the input port
    call ReadInt
    mov  bx, ax             ; BX = the whole code
    call Forward            ; output port
    mov  cx, 4
next:
    mov  ax, bx
    and  ax, 3              ; lowest 2 bits
    call WriteInt
    shr  bx, 2              ; next 2 bits
    loop next
    exit
main ENDP
