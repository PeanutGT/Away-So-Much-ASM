; dev/bit-counter - Bit Counter: SHR moves the low bit into CF, ADC adds CF to the count
main PROC
    call Forward            ; step onto the input port
next:
    call ReadInt
    jc   done
    mov  bx, 0              ; BX = number of 1 bits
count:
    shr  ax, 1
    adc  bx, 0
    cmp  ax, 0
    jne  count
    mov  ax, bx
    call Forward            ; ride the loop: I -> . -> U
    call Forward
    call WriteInt
    call TurnRight          ; U -> down -> left -> left -> up to I
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnRight
    call Forward
    call TurnRight          ; face right again
    jmp  next
done:
    exit
main ENDP
