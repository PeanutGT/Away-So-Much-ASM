; earth/dark-core - Dark Core: right-hand rule. Try right first, then ahead, then left;
; turn back only at a dead end. Only Forward uses battery, so Scan before moving.
main PROC
again:
    call Face               ; turn toward the next tile
    call Forward
    cmp  ax, 5              ; did Face's last Scan see the exit?
    jne  again
    exit
main ENDP

; Face: turn to the next direction by the right-hand rule. Returns AX = that tile (not a wall)
Face PROC
    call TurnRight          ; 1. right
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 2. ahead
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 3. left
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 4. dead end: turn back
    call Scan
ok:
    ret
Face ENDP
