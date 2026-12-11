; tests/big_map - 24 x 14 map: edges, jump pointer and exit far from (0,0)
main PROC
    mov  cx, 23
east:
    call Forward            ; (0,0) -> (23,0): past the old 16-tile width
    loop east
    call Scan               ; east edge: outside the map counts as a wall
    cmp  ax, 1
    jne  fail
    call TurnRight          ; face down
    mov  cx, 12
south:
    call Forward            ; (23,1) .. (23,12); (23,12) is a jump pointer -> (5,13)
    loop south
    call TurnLeft           ; face right
    mov  cx, 18
last:
    call Forward            ; (5,13) -> (23,13) = exit, bottom-right corner
    loop last
fail:
    exit
main ENDP
