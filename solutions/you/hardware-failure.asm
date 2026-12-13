; you/hardware-failure - Hardware Failure:
; a left turn is three right turns, and a
; loop is dec + jne
main PROC
    mov  bx, 18     ; long side
    mov  dx, 10     ; short side
spiral:
    mov  cx, bx
    call Walk
    cmp  dx, 0      ; last side done?
    je   done
    call Left
    mov  cx, dx
    call Walk
    call Left
    sub  bx, 2
    sub  dx, 2
    jmp  spiral
done:
    exit
main ENDP

; Walk: Forward CX times (CX > 0)
Walk PROC
step:
    call Forward
    dec  cx
    jne  step
    ret
Walk ENDP

; Left: TurnLeft is broken
Left PROC
    call TurnRight
    call TurnRight
    call TurnRight
    ret
Left ENDP
