; you/mov-you-asm - mov you, ASM: one more
; time, everything together
main PROC
    ; user: slide bit to bit, count them
    mov  bx, 0      ; bits saved
    call Forward
    call Slide      ; row of ice
    call TurnRight
    call Slide
    call TurnRight
    call Slide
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
    mov  ax, bx     ; bits saved
    call WriteInt
    mov  cx, 7
    call Walk
    call TurnLeft
    mov  cx, 3
    call Walk
    exit
main ENDP

; Slide: every slide ends on a bit.
; Pick it, count it, slide on to the wall
Slide PROC
again:
    call Forward
    call Pick
    inc  bx
    call Scan
    cmp  ax, 1
    jne  again
    ret
Slide ENDP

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
