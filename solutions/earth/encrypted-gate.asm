; earth/encrypted-gate - Encrypted Gate: password = (lock XOR 0F0Fh) SHL 2 (needs ReadLock / Unlock)
; The lock value is random on every run, so the password cannot be hard-coded.
main PROC
    mov  cx, 4
walk:
    call Forward
    loop walk
    call ReadLock           ; AX = lock value
    xor  ax, 0F0Fh
    shl  ax, 2
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
