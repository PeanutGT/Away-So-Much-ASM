; dev/patrol - Patrol: wait until the virus passes in front, then cross
main PROC
    mov  cx, 7
walk:
    call Forward
    loop walk               ; stop beside the virus corridor
seek:
    call Scan
    cmp  ax, 15             ; virus in front?
    jne  seek
pass:
    call Scan
    cmp  ax, 15             ; still in front?
    je   pass
    mov  cx, 5
cross:
    call Forward
    loop cross
    exit
main ENDP
