; main/long-bus - Long Bus: LOOP counts
; down CX (4 blocks)
main PROC
    mov  cx, 15
again:
    call Forward
    loop again
    exit
main ENDP
