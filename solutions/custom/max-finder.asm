; custom/max-finder - Max Finder: keep the
; biggest number so far in BX
main PROC
    call Forward    ; onto the input port
    call ReadInt
    mov  bx, ax     ; first number
again:
    call ReadInt
    jc   done
    cmp  ax, bx
    jle  again
    mov  bx, ax     ; new biggest
    jmp  again
done:
    call TurnLeft
    call Forward    ; onto U
    mov  ax, bx
    call WriteInt
    exit
main ENDP
