; dev/airlock - Airlock: the switch flips
; both gates, so use it on the way in and
; again on the way out
main PROC
    call Forward
    call Forward
    call Forward  ; inside the airlock
    call TurnRight
    call Forward  ; inner gate opens
    call TurnLeft
    call TurnLeft
    call Forward
    call TurnRight
    mov  cx, 4
fetch:
    call Forward
    loop fetch
    call Pick
    call TurnLeft
    call TurnLeft
    mov  cx, 4
back:
    call Forward
    loop back
    call TurnLeft
    call Forward  ; outer gate opens
    call TurnLeft
    call TurnLeft
    call Forward
    call TurnLeft
    mov  cx, 4
home:
    call Forward
    loop home
    call Drop
    exit
main ENDP
