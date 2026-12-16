; custom/max-finder - badge solution: start
; BX at the smallest number, one ReadInt
main PROC
    call Forward
    mov  bx, -32768
again:
    call ReadInt
    jc   done
    cmp  ax, bx
    jle  again
    mov  bx, ax
    jmp  again
done:
    call TurnLeft
    call Forward
    mov  ax, bx
    call WriteInt
    exit
main ENDP
