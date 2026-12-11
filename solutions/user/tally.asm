; user/tally - Tally: count the inputs in a .data variable
.data
count WORD 0

.code
main PROC
    call Forward            ; onto the input port
again:
    call ReadInt
    jc   done
    inc  count
    jmp  again
done:
    call Forward
    call Forward            ; output port
    mov  ax, count
    call WriteInt
    exit
main ENDP
