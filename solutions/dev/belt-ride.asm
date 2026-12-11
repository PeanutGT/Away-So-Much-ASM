; dev/belt-ride - Belt Ride: step on, wait until a wall is ahead, then walk to E
main PROC
    call Forward            ; onto the belt
ride:
    call Scan
    cmp  ax, 1              ; wall ahead = the ride is over
    jne  ride
    call TurnRight
    call Forward
    call Forward
    exit
main ENDP
