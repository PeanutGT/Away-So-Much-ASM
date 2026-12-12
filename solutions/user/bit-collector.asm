; user/bit-collector - Bit Collector:
; follow the wall (as in Follow the Wall)
; and pick up every data bit. Ice makes
; you slide all the way, so counting steps
; does not work.
main PROC
again:
    call Scan
    cmp  ax, 1          ; wall ahead?
    je   turn
    ; floor, ice, data bit or exit: walk
    ; in (ice slides by itself)
    call Forward
    ; Forward keeps AX: was it a data bit?
    cmp  ax, 2
    jne  notBit
    call Pick
notBit:
    cmp  ax, 5          ; was it the exit?
    jne  again
    exit
turn:
    call TurnRight
    jmp  again
main ENDP
