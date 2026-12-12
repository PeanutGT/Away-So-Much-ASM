; earth/subroutine - Subroutine: the
; detour around a block, written once
main PROC
    call Forward
    call Forward
    call Detour
    call Forward
    call Forward
    call Forward
    call Detour
    call Forward
    call Forward
    call Forward
    call Forward
    call Detour
    call Forward
    call Forward
    exit
main ENDP

; from the tile left of a block, facing
; right -> the tile right of it, facing
; right
Detour PROC
    call TurnLeft
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnRight
    call Forward
    call TurnLeft
    ret
Detour ENDP
