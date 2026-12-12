; dev/bit-counter - Bit Counter: SHR moves
; the low bit into CF, ADC adds CF to the
; count
main PROC
    ; step onto the input port
    call Forward
next:
    call ReadInt
    jc   done
    mov  bx, 0  ; BX = number of 1 bits
count:
    shr  ax, 1
    adc  bx, 0
    cmp  ax, 0
    jne  count
    mov  ax, bx
    ; ride the loop: I -> . -> U
    call Forward
    call Forward
    call WriteInt
    ; U -> down -> left -> left -> up to I
    call TurnRight
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnRight
    call Forward
    call TurnRight  ; face right again
    jmp  next
done:
    exit
main ENDP
