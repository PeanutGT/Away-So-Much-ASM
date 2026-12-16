; earth/last-ping - Last Ping: decode with
; XOR, reverse with the stack, then the
; wormhole and the lock with the same key
main PROC
    call Forward    ; onto I
    call ReadInt    ; AX = key
    mov  bx, ax
    mov  cx, 0      ; letters
read:
    call ReadInt
    jc   out
    xor  ax, bx     ; decode
    push ax
    inc  cx
    jmp  read
out:
    call Forward    ; onto U
write:
    pop  ax         ; first letter first
    call WriteInt
    loop write
    call Forward
    call Forward    ; through the wormhole
    call Forward
    call Forward
    call Forward
    call Forward    ; in front of the lock
    call ReadLock
    xor  ax, bx     ; lock XOR key
    call Unlock
    call Forward
    call Forward    ; CPU socket
    exit
main ENDP
