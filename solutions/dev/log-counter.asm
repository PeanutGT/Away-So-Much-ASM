; dev/log-counter - Log Counter: count
; only the 200s in a .data variable
.data
good WORD 0

.code
main PROC
    call Forward  ; onto the input port
again:
    call ReadInt
    jc   done
    cmp  ax, 200
    jne  again              ; not OK: skip
    inc  good
    jmp  again
done:
    call Forward
    call Forward            ; output port
    mov  ax, good
    call WriteInt
    exit
main ENDP
