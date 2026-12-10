; dev/absolute-signal - Absolute Signal: TEST sets SF from the sign bit, NEG flips negatives
main PROC
    call Forward            ; step onto the input port
next:
    call ReadInt
    jc   done               ; no more input
    test ax, ax             ; SF = sign bit
    jns  positive
    neg  ax                 ; -12 -> 12
positive:
    call Forward            ; to the output port
    call WriteInt
    call TurnLeft           ; turn around
    call TurnLeft
    call Forward            ; back to the input port
    call TurnLeft
    call TurnLeft
    jmp  next
done:
    exit
main ENDP
