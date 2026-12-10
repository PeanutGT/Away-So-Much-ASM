; Level 9 — Reverse：用堆疊把輸入倒過來（需要傳送門）
main PROC
    call Forward            ; 站上輸入台
    mov  cx, 0
readLoop:
    call ReadInt
    jc   walk
    push ax
    inc  cx
    jmp  readLoop
walk:
    mov  dx, cx             ; LOOP 會用 CX，先把個數存到 DX
    mov  cx, 6
step:
    call Forward
    loop step
    mov  cx, dx
writeLoop:
    pop  ax
    call WriteInt
    loop writeLoop
    exit
main ENDP
