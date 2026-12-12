; earth/echo-key - Echo Key: the password
; is the lock value
main PROC
    call Forward
    ; the lock is in front now
    call Forward
    call ReadLock  ; AX = lock value
    ; AX is already the password
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
