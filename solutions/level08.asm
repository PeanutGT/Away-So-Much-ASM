; Level 8 — Encrypted Gate：密碼 = (鎖值 XOR 0F0Fh) SHL 2（需要 ReadLock / Unlock）
main PROC
    mov  cx, 4
walk:
    call Forward
    loop walk
    call ReadLock           ; AX = 鎖值
    xor  ax, 0F0Fh
    shl  ax, 2
    call Unlock
    call Forward
    call Forward
    exit
main ENDP
