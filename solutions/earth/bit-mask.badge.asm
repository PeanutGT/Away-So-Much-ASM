; earth/bit-mask - badge solution: no loop,
; the 4 pairs are written one after another
main PROC
    call Forward
    call ReadInt
    mov  bx, ax
    call Forward
    and  ax, 3
    call WriteInt
    shr  bx, 2
    mov  ax, bx
    and  ax, 3
    call WriteInt
    shr  bx, 2
    mov  ax, bx
    and  ax, 3
    call WriteInt
    shr  bx, 2
    mov  ax, bx
    call WriteInt
    exit
main ENDP
