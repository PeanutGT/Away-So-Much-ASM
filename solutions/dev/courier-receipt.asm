; dev/courier-receipt - Courier Receipt:
; the input says how many packets to move;
; count the rest on the way to the output
main PROC
    call Forward  ; input port
    call ReadInt  ; AX = packets to move
    mov  cx, ax
carry:
    call Forward  ; onto the next packet
    call Pick
    call TurnRight
    call Forward  ; the slot below
    call Drop
    call TurnLeft
    call TurnLeft
    call Forward
    call TurnRight
    loop carry
    mov  dx, 0    ; DX = packets left
find:
    call Scan
    cmp  ax, 14   ; output port ahead?
    je   report
    cmp  ax, 3    ; a packet ahead?
    jne  walk
    inc  dx
walk:
    call Forward
    jmp  find
report:
    call Forward
    mov  ax, dx
    call WriteInt ; the receipt
    call Forward  ; CPU socket
    exit
main ENDP
