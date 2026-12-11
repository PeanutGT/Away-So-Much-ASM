; dev/courier - Courier: one packet, one slot, fixed path
main PROC
    call Forward            ; onto the packet
    call Pick
    call Forward
    call Forward
    call Forward
    call Forward
    call TurnRight
    call Forward
    call Forward            ; on the slot
    call Drop
    exit
main ENDP
