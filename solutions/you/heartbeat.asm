; you/heartbeat - Clockwork Heartbeat:
; wait for each virus to pass, then cross
main PROC
    mov  cx, 2
    call Walk
    call Sync          ; lane A
    mov  cx, 4
    call Walk
    call Sync          ; lane B
    mov  cx, 5         ; the last step is
    call Walk          ; onto the belt
ride:
    call Scan          ; wall on the right
    cmp  ax, 1         ; until the bottom
    je   ride
    mov  cx, 2
    call Walk
    call Sync          ; lane C
    mov  cx, 3
    call Walk
    call Sync          ; lane D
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
