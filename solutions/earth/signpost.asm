; earth/signpost - Signpost:
; Scan puts the belt sign's direction in DX
; (flags: scandx). Turn that way, walk to the
; wall, turn up and walk to the socket.
main PROC
    call Scan          ; AX = 12, DX = 1 or 3
    mov  bx, dx        ; keep it: Scan sets DX
    cmp  bx, 3
    je   left
    call TurnRight
    jmp  walk
left:
    call TurnLeft
walk:
    call Forward
    call Scan
    cmp  ax, 1         ; wall: end of the hall
    jne  walk
    cmp  bx, 3
    je   upRight
    call TurnLeft
    jmp  climb
upRight:
    call TurnRight
climb:
    call Forward
    call Scan
    cmp  ax, 1
    jne  climb
    exit
main ENDP
