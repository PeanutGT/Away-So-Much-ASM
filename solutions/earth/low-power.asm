; earth/low-power - Low Power: walk the
; path and stop when the battery is empty
main PROC
again:
    call Scan
    cmp  ax, 1      ; wall ahead?
    jne  go
    call TurnRight
    call Scan
    cmp  ax, 1
    jne  go
    call TurnLeft   ; it was the other way
    call TurnLeft
go:
    call Forward
    call Battery    ; AX = charge left
    cmp  ax, 0
    jne  again
    exit
main ENDP
