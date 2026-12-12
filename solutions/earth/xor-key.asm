; earth/xor-key - XOR Key: password = lock
; XOR 1234h
main PROC
    call Forward
    call Forward
    call Forward
    call ReadLock
    xor  ax, 1234h
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
