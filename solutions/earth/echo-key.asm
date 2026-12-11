; earth/echo-key - Echo Key: the password is the lock value
main PROC
    call Forward
    call Forward            ; the lock is in front now
    call ReadLock           ; AX = lock value
    call Unlock             ; AX is already the password
    call Forward
    call Forward
    exit
main ENDP
