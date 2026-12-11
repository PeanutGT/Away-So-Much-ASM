; main/dark-hall - Dark Hall: walk until the socket is in front, then step on it
main PROC
    mov  cx, 20
search:
    call Scan
    cmp  ax, 5              ; socket ahead?
    je   found
    call Forward
    loop search
found:
    call Forward
    exit
main ENDP
