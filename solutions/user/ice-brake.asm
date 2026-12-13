; user/ice-brake - Ice Brake: the closed
; gate is a brake, the switch opens it
main PROC
    call Forward  ; the gate stops you
    call TurnRight
    call Forward  ; down to the relic
    call Pick
    call TurnLeft
    call Forward  ; slide onto the switch
    call TurnLeft
    call TurnLeft
    call Forward  ; back to the relic tile
    call TurnRight
    call Forward  ; up to the main bus
    call TurnRight
    call Forward  ; stop on the open gate
    call Forward  ; slide on to E
    exit
main ENDP
