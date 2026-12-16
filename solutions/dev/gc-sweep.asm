; dev/gc-sweep - GC Sweep: Courier Receipt
; plus Patrol: count, wait, then cross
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
count:
    call Scan
    cmp  ax, 0    ; empty: lane next
    je   lane
    cmp  ax, 3
    jne  step
    inc  dx
step:
    call Forward
    jmp  count
lane:
    call Forward
seek:
    call Scan
    cmp  ax, 15   ; virus in front?
    jne  seek
pass:
    call Scan
    cmp  ax, 15   ; still in front?
    je   pass
    mov  cx, 4
cross:
    call Forward
    loop cross
    mov  ax, dx
    call WriteInt
    call Forward  ; CPU socket
    exit
main ENDP
