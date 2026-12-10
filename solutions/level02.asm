; Level 2 — Long Bus：LOOP 與 CX 計數（4 塊積木）
main PROC
    mov  cx, 15
again:
    call Forward
    loop again
    exit
main ENDP
