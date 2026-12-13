; you/stack-frame - Stack Frame Maze: a
; recursive walk. Explore checks left,
; ahead and right, and calls itself for
; every open way.
main PROC
    call Explore
    exit
main ENDP

; Explore: visit everything past here.
; Ends facing back the way we came in.
Explore PROC
    call TurnLeft
    mov  cx, 3       ; left, ahead, right
try:
    call Scan
    cmp  ax, 1       ; wall?
    je   next
    push cx
    push ax          ; save the Scan
    call Forward
    pop  ax
    cmp  ax, 2       ; a data bit?
    jne  deeper
    call Pick
deeper:
    call Explore     ; the same job again
    call Forward     ; step back
    call TurnRight
    call TurnRight
    pop  cx
next:
    call TurnRight
    loop try
    ret
Explore ENDP
