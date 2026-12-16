; earth/portal-hop - Portal Hop: walk
; through the wormhole until E is ahead
main PROC
again:
    call Scan
    cmp  ax, 5    ; CPU socket ahead?
    je   last
    call Forward  ; wormholes move you
    jmp  again
last:
    call Forward
    exit
main ENDP
