; earth/momentum-surf - Momentum Surf:
; two steps, the belts, buses and the
; wormhole do the rest for free
main PROC
    call Forward  ; step 1: onto the belt
    call Ride     ; belt, bus, wormhole
    call TurnLeft
    call TurnLeft
    call Forward  ; step 2: bus to belt
    call Ride     ; belt into E
    exit
main ENDP

; Ride: wait until a wall is ahead
Ride PROC
again:
    call Scan
    cmp  ax, 1
    jne  again
    ret
Ride ENDP
