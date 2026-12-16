; dev/byte-sensors - Byte Sensors: MOVSX
; and CBW keep the sign, MOVZX does not
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
again:
    call ReadInt
    jc   done
    movsx bx, ah    ; temperature (signed)
    movzx cx, al    ; humidity (unsigned)
    call ReadInt
    cbw             ; pressure: AL -> AX
    mov  dx, ax
    call Forward
    mov  ax, bx
    call WriteInt
    mov  ax, cx
    call WriteInt
    mov  ax, dx
    call WriteInt
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    jmp  again
done:
    exit
main ENDP
