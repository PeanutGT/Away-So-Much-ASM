; you/clockwork-heartbeat - Clockwork
; Heartbeat: every block is 1 clock, so
; the rests (Scan) set the rhythm
main PROC
    ; 5 steps
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    ; rest 3 beats
    call Scan
    call Scan
    call Scan
    ; 6 steps
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    ; rest 2 beats
    call Scan
    call Scan
    ; 4 steps
    call Forward
    call Forward
    call Forward
    call Forward
    ; rest 2 beats
    call Scan
    call Scan
    ; 3 steps
    call Forward
    call Forward
    call Forward
    ; rest 3 beats
    call Scan
    call Scan
    call Scan
    ; 7 steps
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    call Forward
    exit
main ENDP
