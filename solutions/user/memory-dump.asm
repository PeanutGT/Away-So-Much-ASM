; user/memory-dump - Memory Dump: store
; the inputs at a fixed address
main PROC
    call Forward    ; onto the input port
    mov  si, 0300h
again:
    call ReadInt
    jc   done
    mov  [si], ax
    add  si, 2      ; next WORD
    jmp  again
done:
    call Forward
    call Forward
    call Forward    ; CPU socket
    exit
main ENDP
