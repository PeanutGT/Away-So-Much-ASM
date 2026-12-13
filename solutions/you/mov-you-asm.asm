; you/mov-you-asm - mov you, ASM: one more
; time, everything together
main PROC
    ; user: slide from bit to bit
    call Forward
    call Forward    ; slide to bit 1
    call Pick
    call TurnRight
    call Forward    ; bit 2
    call Pick
    call TurnRight
    call Forward    ; bit 3
    call Pick
    ; dev: packet, virus, slot, switch
    call TurnLeft
    mov  cx, 5
    call Walk
    call Pick       ; the packet
    call TurnLeft
    mov  cx, 4
    call Walk
    call Sync       ; virus lane
    mov  cx, 4
    call Walk
    call Drop       ; slot
    mov  cx, 6      ; switch, door, portal
    call Walk
    ; earth: encrypted lock, report, home
    mov  cx, 2
    call Walk
    call ReadLock
    xor  ax, 0A5A5h
    call Unlock
    mov  cx, 4
    call Walk
    call TurnRight
    mov  cx, 5
    call Walk
    mov  ax, 3      ; bits saved
    call WriteInt
    mov  cx, 7
    call Walk
    call TurnLeft
    mov  cx, 3
    call Walk
    exit
main ENDP

; Walk: Forward CX times
Walk PROC
step:
    call Forward
    loop step
    ret
Walk ENDP

; Sync: wait until the virus in front has
; just walked away
Sync PROC
come:
    call Scan
    cmp  ax, 15
    jne  come
go:
    call Scan
    cmp  ax, 15
    je   go
    ret
Sync ENDP
