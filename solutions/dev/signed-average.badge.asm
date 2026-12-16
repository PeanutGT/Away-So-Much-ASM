; dev/signed-average - badge solution: no
; CWD, DX gets the sign of AX by hand
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
group:
    mov  bx, 0      ; sum of w x r
    mov  si, 0      ; sum of weights
pair:
    call ReadInt
    jc   done
    test ax, ax     ; weight 0 = end
    jz   avg
    mov  cx, ax     ; weight
    add  si, ax
    call ReadInt    ; reading
    imul cx         ; DX:AX = r x w
    add  bx, ax
    jmp  pair
avg:
    mov  ax, bx
    mov  dx, 0
    test ax, ax
    jns  pos
    mov  dx, -1     ; negative: DX = 0FFFFh
pos:
    idiv si         ; AX = average
    call Forward
    call WriteInt
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    jmp  group
done:
    exit
main ENDP
