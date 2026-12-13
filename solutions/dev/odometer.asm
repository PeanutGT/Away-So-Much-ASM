; dev/odometer - Odometer: 32-bit minus
; with SUB on the low words and SBB on the
; high words (SBB also takes the borrow)
main PROC
    call Forward  ; onto the input port
next:
    call ReadInt
    jc   done
    mov  bx, ax   ; target, low word
    call ReadInt
    mov  dx, ax   ; target, high word
    call ReadInt
    mov  si, ax   ; done, low word
    call ReadInt  ; AX = done, high word
    sub  bx, si   ; low words, CF = borrow
    sbb  dx, ax   ; high words - borrow
    call Forward
    call Forward  ; output port
    mov  ax, bx
    call WriteInt
    mov  ax, dx
    call WriteInt
    ; walk back to the input port
    call TurnRight
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnRight
    call Forward
    call TurnRight
    jmp  next
done:
    exit
main ENDP
