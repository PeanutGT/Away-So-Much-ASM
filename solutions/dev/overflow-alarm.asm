; dev/overflow-alarm - Overflow Alarm:
; OF, not CF, flags a bad signed sum
main PROC
    call Forward  ; onto the input port
next:
    call ReadInt
    jc   done
    mov  bx, ax
    call ReadInt
    add  ax, bx
    jno  fine     ; the signed sum fits
    mov  ax, 7FFFh  ; overflow alarm
fine:
    call Forward
    call Forward  ; output port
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
