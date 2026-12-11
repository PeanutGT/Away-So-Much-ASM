; dev/log-counter - Log Counter: count the inputs in a .data variable
.data
lines WORD 0

.code
main PROC
    call Forward            ; onto the input port
again:
    call ReadInt
    jc   done
    inc  lines
    jmp  again
done:
    call Forward
    call Forward            ; output port
    mov  ax, lines
    call WriteInt
    exit
main ENDP
