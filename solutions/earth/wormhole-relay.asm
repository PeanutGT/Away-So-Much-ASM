; earth/wormhole-relay - Wormhole Relay:
; the wormhole keeps your facing; turn
; until the cryo-bus is ahead, then slide
main PROC
    call Forward
    call Forward  ; into the wormhole
look:
    call Scan
    cmp  ax, 10   ; cryo-bus ahead?
    je   go
    call TurnRight
    jmp  look
go:
    call Forward  ; slide to E
    exit
main ENDP
