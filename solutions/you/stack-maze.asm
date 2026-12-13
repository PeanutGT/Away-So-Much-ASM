; you/stack-maze - Stack Frame Maze:
; a tree maze, so plain recursion visits
; every branch without remembering it
main PROC
    call Explore
    exit
main ENDP

; Explore: visit every branch left, ahead
; and right of this tile. Ends facing back
; the way it came in
Explore PROC
    call TurnLeft
    mov  cx, 3
try:
    call Scan
    cmp  ax, 1      ; wall?
    je   next
    push cx         ; inner call uses CX
    call Forward
    cmp  ax, 2      ; stepped on a bit?
    jne  deeper
    call Pick
deeper:
    call Explore    ; now facing back here
    call Forward
    call TurnRight
    call TurnRight
    pop  cx
next:
    call TurnRight
    loop try
    ret
Explore ENDP
