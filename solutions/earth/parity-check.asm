; earth/parity-check - Parity Check: PF
; tells whether the low byte has an even
; number of 1 bits; OR sets bit 7
main PROC
    call Forward  ; onto the input port
    call TurnLeft ; face the output port
next:
    call ReadInt
    jc   done
    and  ax, 7Fh  ; sets PF for the byte
    jp   even     ; even number of 1s
    or   ax, 80h  ; odd: set bit 7
even:
    call Forward  ; output port
    call WriteInt
    call Forward  ; wormhole back
    call Forward  ; input port
    jmp  next
done:
    exit
main ENDP
