; main/boot - Boot: instructions run one
; after another
main PROC
    call Forward
    call Forward
    call Forward
    call Forward
    call TurnRight
    call Forward
    call Forward
    call TurnLeft
    call Forward
    call Forward
    call Forward
    exit
main ENDP
