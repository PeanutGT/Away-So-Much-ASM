; earth/call-frame - Call Frame: arguments
; on the stack, [bp+n] to read them, ret 4
; to remove them
main PROC
    call Forward    ; onto the input port
    call TurnLeft   ; U is above
again:
    call ReadInt
    jc   done
    mov  bx, ax     ; key
    call ReadInt    ; value
    call Forward    ; onto U
    push ax         ; argument 1: value
    push bx         ; argument 2: key
    call Send
    call TurnLeft   ; back to the input
    call TurnLeft
    call Forward
    call TurnLeft
    call TurnLeft
    jmp  again
done:
    exit
main ENDP

; Send(value, key): writes value XOR key
Send PROC
    pusha           ; 16 bytes
    mov  bp, sp
    mov  ax, [bp+20] ; value
    xor  ax, [bp+18] ; key
    call WriteInt
    popa
    ret  4          ; drop 2 arguments
Send ENDP
