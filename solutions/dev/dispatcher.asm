; dev/dispatcher - Dispatcher: a jump
; table picks the code for each command
.data
table WORD c0, c1, c2, c3, c4, c5

.code
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
    lea  si, table
    mov  dx, 0      ; the counter
next:
    call ReadInt
    jc   done
    mov  bx, ax
    add  bx, bx     ; 2 bytes per entry
    jmp  WORD PTR [si+bx]
c0:
    inc  dx
    jmp  next
c1:
    sub  dx, 1
    jmp  next
c2:
    add  dx, dx
    jmp  next
c3:
    neg  dx
    jmp  next
c5:
    mov  dx, 0
    jmp  next
c4:
    call Forward
    mov  ax, dx
    call WriteInt
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    jmp  next
done:
    exit
main ENDP
