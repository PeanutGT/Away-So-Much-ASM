; main/turn-signal - Turn Signal: socket ahead -> step on it, wall ahead -> turn right, else forward
main PROC
again:
    call Scan
    cmp  ax, 5              ; socket ahead?
    je   arrive
    cmp  ax, 1              ; wall ahead?
    jne  go
    call TurnRight
    jmp  again
go:
    call Forward
    jmp  again
arrive:
    call Forward
    exit
main ENDP
