; you/hardware-failure - Hardware Failure:
; TurnLeft is broken, so build it from
; three right turns
main PROC
again:
    call Scan
    cmp  ax, 5     ; socket ahead?
    je   done
    cmp  ax, 1     ; wall ahead?
    jne  step
    call Left
    jmp  again
step:
    call Forward
    jmp  again
done:
    call Forward
    exit
main ENDP

; Left: 3 x right = 1 x left
Left PROC
    call TurnRight
    call TurnRight
    call TurnRight
    ret
Left ENDP
