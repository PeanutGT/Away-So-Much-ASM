; dev/area-scan - Area Scan: MUL leaves a
; 32-bit answer in DX:AX, write both words
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
again:
    call ReadInt
    jc   done
    mov  bx, ax     ; width
    call ReadInt    ; AX = height
    mul  bx         ; DX:AX = AX * BX
    call Forward    ; output port
    call WriteInt   ; low word
    mov  ax, dx
    call WriteInt   ; high word
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    jmp  again
done:
    exit
main ENDP
