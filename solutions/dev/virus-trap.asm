; dev/virus-trap - Virus Trap: let the
; virus walk into the side room, then shut
; the gate behind it
main PROC
    call Forward
    call Forward  ; wait below the switch
seek:
    call Scan
    cmp  ax, 15   ; virus on the switch?
    jne  seek
pass:
    call Scan
    cmp  ax, 15   ; gone to the side room?
    je   pass
    call Forward  ; switch: the gate shuts
    call TurnRight
    mov  cx, 8
fetch:
    call Forward
    loop fetch
    call Pick
    call TurnLeft
    call TurnLeft
    mov  cx, 8
back:
    call Forward
    loop back
    call TurnLeft
    call Forward
    call Forward  ; slot
    call Drop
    exit
main ENDP
