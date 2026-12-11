; main/echo - Echo: copy exactly 3 numbers, walking the little square each time
main PROC
    call Forward            ; onto the input port
    mov  cx, 3
again:
    call ReadInt
    call Forward
    call TurnRight
    call Forward            ; output port
    call WriteInt
    call TurnRight
    call Forward
    call TurnRight
    call Forward            ; back on the input port
    call TurnRight
    loop again
    exit
main ENDP
