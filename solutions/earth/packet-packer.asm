; earth/packet-packer - Packet Packer: OR
; drops a reading into the low 4 bits, ROR
; rotates it up to the top
main PROC
    call Forward  ; onto the input port
    call TurnLeft ; face the output port
next:
    mov  bx, 0
    mov  cx, 4    ; 4 readings per word
pack:
    call ReadInt
    jc   done
    or   bx, ax   ; into the low 4 bits
    ror  bx, 4    ; rotate them to the top
    loop pack
    mov  ax, bx
    call Forward  ; output port
    call WriteInt
    call Forward  ; wormhole back
    call Forward  ; input port
    jmp  next
done:
    exit
main ENDP
