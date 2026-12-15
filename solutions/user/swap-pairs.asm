; user/swap-pairs - Swap Pairs: keep the
; first number in BX, write the second,
; then XCHG brings the first one back
main PROC
    call Forward    ; onto the input port
    call TurnRight  ; U is below
again:
    call ReadInt
    jc   done
    mov  bx, ax     ; first of the pair
    call ReadInt    ; AX = second
    call Forward    ; output port
    call WriteInt
    xchg ax, bx     ; AX = first again
    call WriteInt
    call TurnRight  ; back to the input
    call TurnRight
    call Forward
    call TurnRight
    call TurnRight
    jmp  again
done:
    exit
main ENDP
