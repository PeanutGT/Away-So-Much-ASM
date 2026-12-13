; you/mov-you-asm - mov you, ASM: every
; mechanic from user, dev and earth in a
; row
main PROC
    call Forward    ; slide to the 1st bit
    call Pick
    call TurnRight
    call Forward    ; slide down
    call Pick
    call TurnLeft
    call Forward    ; slide right
    call Pick
    call TurnLeft
    call Forward    ; slide up
    call TurnRight
    call Forward
    call TurnRight
    call Forward    ; onto the belt
ride:
    call Scan
    cmp  ax, 8      ; switch ahead?
    jne  ride
seek:
    call Scan
    cmp  ax, 15     ; virus on it?
    jne  seek
pass:
    call Scan
    cmp  ax, 15     ; still there?
    je   pass
    call Forward    ; switch: gate shuts
    call TurnLeft
    mov  cx, 8
fetch:
    call Forward
    loop fetch
    call Pick
    call TurnRight
    call Forward    ; onto the belt
slot:
    call Scan
    cmp  ax, 0
    jne  slot
    call Drop
    call Forward
    call Forward    ; wormhole
    call Forward    ; input port
    xor  cx, cx
echo:
    call ReadInt
    jc   back
    push ax
    inc  cx
    jmp  echo
back:
    call Forward
    call Forward
write:
    pop  ax
    call WriteInt
    loop write
    call TurnLeft
    mov  cx, 5
walk:
    call Forward
    loop walk
    call ReadLock
    xor  ax, 1F2Eh
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
