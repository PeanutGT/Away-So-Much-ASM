; main/follow-wall - Follow the Wall: CMP
; and conditional jumps
main PROC
again:
    call Scan
    cmp  ax, 5          ; exit ahead?
    je   arrive
    cmp  ax, 1          ; wall ahead?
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
