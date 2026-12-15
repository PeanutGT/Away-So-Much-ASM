; earth/mirror-signal - Mirror Signal:
; reverse 16 bits with RCR and RCL
main PROC
    call Forward        ; onto I
    call TurnLeft       ; face U
next:
    call ReadInt
    jc   done
    mov  bx, 0
    mov  cx, 16
rev:
    rcr  ax, 1          ; bit 0 -> CF
    rcl  bx, 1          ; CF -> BX bit 0
    loop rev
    mov  ax, bx
    call Forward        ; onto U
    call WriteInt
    call Forward        ; wormhole back
    call Forward        ; onto I
    jmp  next
done:
    exit
main ENDP
