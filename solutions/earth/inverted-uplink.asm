; earth/inverted-uplink - Inverted Uplink:
; the password is NOT the lock value
main PROC
    call Forward
    call Forward
    call ReadLock
    not  ax         ; flip all 16 bits
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
