; dev/belt-ride - Belt Ride: step on, wait
; until a wall is ahead, then walk to E
main PROC
    call Forward  ; onto the belt
ride:
    call Scan
    ; wall ahead = the ride is over
    cmp  ax, 1
    jne  ride
    call TurnRight
    call Forward
    call Forward
    exit
main ENDP
