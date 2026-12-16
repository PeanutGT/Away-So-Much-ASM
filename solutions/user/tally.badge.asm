; user/tally - badge solution: count in a
; register instead of a .data variable
main PROC
    call Forward
again:
    call ReadInt
    jc   done
    inc  dx
    jmp  again
done:
    call Forward
    call Forward
    mov  ax, dx
    call WriteInt
    exit
main ENDP
