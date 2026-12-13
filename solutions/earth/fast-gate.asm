; earth/fast-gate - Fast Gate (clock
; golf): password = lock / 4 * 8 within 11
; clocks. No loop and no DIV / MUL: a
; shift is one block, and blocks are
; clocks.
main PROC
    call Forward
    call Forward
    call Forward
    call Forward
    call ReadLock      ; AX = lock value
    shr  ax, 2         ; / 4
    shl  ax, 3         ; * 8
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
